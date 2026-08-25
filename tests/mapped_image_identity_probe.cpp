#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include <psapi.h>

#include <cstdint>
#include <algorithm>
#include <cstdio>
#include <cstring>

#ifndef OGC_FIXTURE_VARIANT
#error OGC_FIXTURE_VARIANT must be A or B
#endif

#if OGC_FIXTURE_VARIANT == 1
#define OGC_MARKER "OGC-MAPPED-IMAGE-FIXTURE-A-20260824"
#else
#define OGC_MARKER "OGC-MAPPED-IMAGE-FIXTURE-B-20260824"
#endif
#define OGC_REPLACEMENT_MARKER "OGC-MAPPED-IMAGE-FIXTURE-B-20260824"

// This executable is deliberately a small, project-owned PE.  The two
// builds differ only in this marker and their resulting file bytes.  It is
// never a Skyrim fixture and is only launched by the isolated Proton runner.
extern "C" __declspec(dllexport) const char *OgcmappedImageFixtureMarker()
{
    static const char marker[] = OGC_MARKER;
    return marker;
}

using NtAreMappedFilesTheSame = LONG (NTAPI *)(PVOID, PVOID);

struct FileDigest {
    std::uint64_t size = 0;
    char sha256[65]{};
    bool marker = false;
};

struct Mapping {
    HANDLE file = INVALID_HANDLE_VALUE;
    HANDLE mapping = nullptr;
    void *view = nullptr;
    FileDigest digest{};
};

static bool is_hex_nonce(const wchar_t *value)
{
    if (!value || !*value) return false;
    int length = 0;
    for (; value[length]; ++length) {
        const wchar_t c = value[length];
        if (length >= 64 || !((c >= L'0' && c <= L'9') ||
                              (c >= L'a' && c <= L'f') ||
                              (c >= L'A' && c <= L'F'))) return false;
    }
    return length >= 16;
}

static bool read_environment(const wchar_t *name, wchar_t *output, DWORD capacity)
{
    const DWORD length = GetEnvironmentVariableW(name, output, capacity);
    return length != 0 && length < capacity;
}

static bool write_file_new(const wchar_t *path, const char *text)
{
    HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE,
                              nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const DWORD length = static_cast<DWORD>(std::strlen(text));
    DWORD written = 0;
    const bool ok = WriteFile(file, text, length, &written, nullptr) && written == length;
    CloseHandle(file);
    return ok;
}

static bool file_exists(const wchar_t *path)
{
    const DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static bool hash_file(const wchar_t *path, const char *required_marker, FileDigest &result)
{
    result = {};
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD object_size = 0;
    DWORD object_result_size = 0;
    DWORD hash_length = 0;
    DWORD hash_result_size = 0;
    bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
                                reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size),
                                &object_result_size, 0) == 0 &&
              object_result_size == sizeof(DWORD) && object_size > 0 &&
              object_size <= 1024 * 1024 &&
              BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH,
                                reinterpret_cast<PUCHAR>(&hash_length), sizeof(hash_length),
                                &hash_result_size, 0) == 0 &&
              hash_result_size == sizeof(DWORD) && hash_length == 32;
    PUCHAR object = nullptr;
    if (ok) object = reinterpret_cast<PUCHAR>(HeapAlloc(GetProcessHeap(), 0, object_size));
    if (ok && object) ok = BCryptCreateHash(algorithm, &hash, object, object_size,
                                             nullptr, 0, 0) == 0;
    char marker_window[128]{};
    SIZE_T marker_length = std::strlen(required_marker);
    SIZE_T marker_bytes = 0;
    BYTE buffer[64 * 1024];
    std::uint64_t total = 0;
    while (ok) {
        DWORD read = 0;
        if (!ReadFile(file, buffer, sizeof(buffer), &read, nullptr)) { ok = false; break; }
        if (!read) break;
        if (BCryptHashData(hash, buffer, read, 0) != 0) { ok = false; break; }
        total += read;
        if (total > 64 * 1024 * 1024) { ok = false; break; }
        // The marker is in the PE's read-only data section.  Keep a bounded
        // rolling window so a chunk boundary cannot make this a false result.
        for (DWORD index = 0; index < read && !result.marker; ++index) {
            if (marker_bytes == sizeof(marker_window)) {
                std::memmove(marker_window, marker_window + 1, sizeof(marker_window) - 1);
                --marker_bytes;
            }
            marker_window[marker_bytes++] = static_cast<char>(buffer[index]);
            if (marker_bytes >= marker_length &&
                std::search(marker_window, marker_window + marker_bytes,
                            required_marker, required_marker + marker_length) !=
                    marker_window + marker_bytes) result.marker = true;
        }
        if (read < sizeof(buffer)) break;
    }
    BYTE digest[32]{};
    if (ok) ok = BCryptFinishHash(hash, digest, hash_length, 0) == 0;
    if (ok) {
        static const char hex[] = "0123456789abcdef";
        for (unsigned int index = 0; index < sizeof(digest); ++index) {
            result.sha256[index * 2] = hex[digest[index] >> 4];
            result.sha256[index * 2 + 1] = hex[digest[index] & 0x0f];
        }
        result.sha256[64] = '\0';
        result.size = total;
    }
    if (hash) BCryptDestroyHash(hash);
    if (object) HeapFree(GetProcessHeap(), 0, object);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    CloseHandle(file);
    return ok;
}

static void close_image(Mapping &mapping);

static bool open_image(const wchar_t *path, const char *marker, Mapping &result)
{
    result = {};
    result.file = INVALID_HANDLE_VALUE;
    if (!hash_file(path, marker, result.digest) || !result.digest.marker) return false;
    result.file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (result.file == INVALID_HANDLE_VALUE) return false;
    result.mapping = CreateFileMappingW(result.file, nullptr, PAGE_READONLY | SEC_IMAGE, 0, 0, nullptr);
    if (!result.mapping) {
        close_image(result);
        return false;
    }
    result.view = MapViewOfFile(result.mapping, FILE_MAP_READ, 0, 0, 0);
    if (!result.view) {
        close_image(result);
        return false;
    }
    return true;
}

static void close_image(Mapping &mapping)
{
    if (mapping.view) UnmapViewOfFile(mapping.view);
    if (mapping.mapping) CloseHandle(mapping.mapping);
    if (mapping.file != INVALID_HANDLE_VALUE) CloseHandle(mapping.file);
    mapping = {};
    mapping.file = INVALID_HANDLE_VALUE;
}

static const char *classification(LONG status, bool resolved)
{
    if (!resolved) return "not-established";
    if (static_cast<std::uint32_t>(status) == 0x00000000u) return "same";
    if (static_cast<std::uint32_t>(status) == 0xc00000d4u) return "different";
    return "not-established";
}

static void print_status(char *output, std::size_t capacity, const char *name,
                         LONG status, bool resolved)
{
    if (!resolved) {
        std::snprintf(output, capacity, "%s=not-called\n", name);
    } else {
        std::snprintf(output, capacity, "%s=0x%08lx\n", name,
                      static_cast<unsigned long>(static_cast<std::uint32_t>(status)));
    }
}

int wmain()
{
    wchar_t nonce[65]{};
    wchar_t control[1024]{};
    if (!read_environment(L"OGC_MAPPED_IMAGE_NONCE", nonce, ARRAYSIZE(nonce)) ||
        !is_hex_nonce(nonce) || !read_environment(L"OGC_MAPPED_IMAGE_CONTROL_DIR", control,
                                                   ARRAYSIZE(control))) return 31;
    char nonce_ascii[65]{};
    for (int index = 0; nonce[index] && index < 64; ++index) {
        nonce_ascii[index] = static_cast<char>(nonce[index]);
    }
    wchar_t self_path[32768]{};
    const DWORD self_length = GetModuleFileNameW(nullptr, self_path, ARRAYSIZE(self_path));
    if (!self_length || self_length >= ARRAYSIZE(self_path)) return 32;
    wchar_t ready_path[1100]{}, continue_path[1100]{}, result_path[1100]{};
    if (swprintf_s(ready_path, ARRAYSIZE(ready_path), L"%ls\\ready", control) < 0 ||
        swprintf_s(continue_path, ARRAYSIZE(continue_path), L"%ls\\continue", control) < 0 ||
        swprintf_s(result_path, ARRAYSIZE(result_path), L"%ls\\result", control) < 0) return 33;

    Mapping retained{};
    retained.file = INVALID_HANDLE_VALUE;
    if (!open_image(self_path, OGC_MARKER, retained)) return 34;
    MEMORY_BASIC_INFORMATION memory{};
    const bool mem_image = VirtualQuery(reinterpret_cast<void *>(GetModuleHandleW(nullptr)),
                                         &memory, sizeof(memory)) == sizeof(memory) &&
                           memory.Type == MEM_IMAGE;
    wchar_t mapped_name[32768]{};
    const DWORD mapped_length = GetMappedFileNameW(GetCurrentProcess(), GetModuleHandleW(nullptr),
                                                   mapped_name, ARRAYSIZE(mapped_name));
    const bool mapped_name_available = mapped_length != 0 && mapped_length < ARRAYSIZE(mapped_name);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    NtAreMappedFilesTheSame compare = ntdll ? reinterpret_cast<NtAreMappedFilesTheSame>(
        GetProcAddress(ntdll, "NtAreMappedFilesTheSame")) : nullptr;
    const bool resolved = compare != nullptr;
    if (!write_file_new(ready_path, "OGC-MAPPED-IMAGE-IDENTITY-READY-V1\n")) {
        close_image(retained);
        return 35;
    }
    ULONGLONG deadline = GetTickCount64() + 30000;
    while (!file_exists(continue_path)) {
        if (GetTickCount64() >= deadline) { close_image(retained); return 36; }
        Sleep(25);
    }
    Mapping replacement{};
    replacement.file = INVALID_HANDLE_VALUE;
    if (!open_image(self_path, OGC_REPLACEMENT_MARKER, replacement)) {
        close_image(retained);
        return 37;
    }
    LONG module_retained = 0, module_replacement = 0, retained_replacement = 0;
    if (resolved) {
        module_retained = compare(reinterpret_cast<void *>(GetModuleHandleW(nullptr)), retained.view);
        module_replacement = compare(reinterpret_cast<void *>(GetModuleHandleW(nullptr)), replacement.view);
        retained_replacement = compare(retained.view, replacement.view);
    }
    char output[4096]{};
    std::snprintf(output, sizeof(output),
                  "OGC-MAPPED-IMAGE-IDENTITY-CHILD-V1\n"
                  "operation_nonce=%s\n"
                  "module_mem_image=%s\n"
                  "mapped_filename_available=%s\n"
                  "current_size=%llu\ncurrent_sha256=%s\ncurrent_marker=%s\n"
                  "retained_a_size=%llu\nretained_a_sha256=%s\nretained_a_marker=%s\n"
                  "replacement_b_size=%llu\nreplacement_b_sha256=%s\nreplacement_b_marker=%s\n"
                  "nt_are_mapped_files_the_same=%s\n",
                  nonce_ascii, mem_image ? "true" : "false", mapped_name_available ? "true" : "false",
                  static_cast<unsigned long long>(replacement.digest.size), replacement.digest.sha256,
                  replacement.digest.marker ? "B" : "missing",
                  static_cast<unsigned long long>(retained.digest.size), retained.digest.sha256,
                  retained.digest.marker ? "A" : "missing",
                  static_cast<unsigned long long>(replacement.digest.size), replacement.digest.sha256,
                  replacement.digest.marker ? "B" : "missing",
                  resolved ? "resolved" : "absent");
    const std::size_t used = std::strlen(output);
    if (used + 512 >= sizeof(output)) { close_image(replacement); close_image(retained); return 38; }
    char *cursor = output + used;
    print_status(cursor, sizeof(output) - used, "module_vs_retained_a", module_retained, resolved);
    cursor += std::strlen(cursor);
    print_status(cursor, sizeof(output) - (cursor - output), "module_vs_replacement_b",
                 module_replacement, resolved);
    cursor += std::strlen(cursor);
    print_status(cursor, sizeof(output) - (cursor - output), "retained_a_vs_replacement_b",
                 retained_replacement, resolved);
    cursor += std::strlen(cursor);
    std::snprintf(cursor, sizeof(output) - (cursor - output),
                  "module_vs_retained_a_class=%s\nmodule_vs_replacement_b_class=%s\n"
                  "retained_a_vs_replacement_b_class=%s\n",
                  classification(module_retained, resolved),
                  classification(module_replacement, resolved),
                  classification(retained_replacement, resolved));
    const bool wrote = write_file_new(result_path, output);
    close_image(replacement);
    close_image(retained);
    return wrote ? 0 : 39;
}
