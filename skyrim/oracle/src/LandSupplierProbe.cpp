#include "PCH.h"
#include "LandSupplierProbe.h"

#include <bcrypt.h>
#include <climits>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <xmmintrin.h>

namespace grass_oracle
{
    namespace
    {
        constexpr std::string_view kMode = "land-supplier-v1";
        constexpr std::string_view kContract = "ogc-land-supplier-v1";
        constexpr std::string_view kOriginalImage =
            "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9";
        constexpr std::string_view kDerivedImage =
            "d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b";
        constexpr std::size_t kMaximumEvents = 4096u;
        constexpr std::size_t kMaximumEventBytes = 8u * 1024u * 1024u;
        constexpr std::size_t kMaximumPayload = 2u * 1024u * 1024u;
        constexpr std::size_t kMaximumPayloadTotal = 32u * 1024u * 1024u;
        constexpr ULONGLONG kTimeBudget = 120000u;
        constexpr ULONGLONG kStableInterval = 500u;
        constexpr std::size_t kMaximumSources = 64u;

        struct CodeWindow
        {
            std::uint32_t rva;
            std::uint32_t size;
            std::string_view sha256;
        };
        // Complete .pdata ranges from the pinned derived PE, not guessed
        // prologues. Hashes are checked against current executable image pages.
        constexpr std::array kWindows{
            CodeWindow{ 0x2A7960u, 0xFCu, "de1bbcda937df1d52db8da5d4a14f301f483d6a93010d2e1be44a2b753b1beaf" },
            CodeWindow{ 0x2A7A70u, 0xFFFu, "d750c696f2895a43914ca80eca7ee29358db9899afc91f5b1568e7e0aa2d43ad" },
            CodeWindow{ 0x1C8190u, 0x199u, "99a0e70594f60f8db507d8bff5f5fe17eb71a3c2b269d627c72c8d38c1688a80" },
            CodeWindow{ 0x1C8640u, 0x219u, "e8186a397a6b7af0af669b777ddb846585a0b943173f9fb9b16cdd8e544a7fcf" }
        };
        constexpr CodeWindow kResolverWindow{
            0x306A50u, 0x275u, "cd1d3acd60e6ea6fcd5dfe975e54a2772417a497edd7fe6580c45620603b03f6"
        };
        constexpr std::array<std::uint32_t, 8> kReadSites{
            0x2A7CC1u, 0x2A7D86u, 0x2A7E5Fu, 0x2A7EEFu,
            0x2A7F42u, 0x2A874Bu, 0x2A87F1u, 0x2A88F5u
        };
        using Reader = bool (*)(RE::TESObjectLAND*);
        using AlphaRepair = void (*)(RE::TESObjectLAND*);
        using ResolveCell = RE::TESObjectCELL*(RE::TESWorldSpace*, std::int32_t, std::int32_t);
        using Seek = bool (*)(RE::TESFile*, std::uint32_t);
        using ReadData = bool (*)(RE::TESFile*, void*, std::uint32_t);
        Reader g_reader{};
        AlphaRepair g_alphaRepair{};
        ResolveCell* g_resolveCell{};
        Seek g_seek{};
        ReadData g_read{};
        std::uintptr_t g_base{};
        std::uint32_t g_cellId{};
        std::int32_t g_cellX{};
        std::int32_t g_cellY{};
        std::string g_runId;
        std::string g_windows;
        std::string g_resolverPin;
        ULONGLONG g_startedAt{};
        std::atomic<bool> g_terminal{};
        std::atomic<bool> g_failure{};
        std::atomic<bool> g_overflow{};
        std::atomic<bool> g_loggingFailure{};
        std::atomic<bool> g_tickQueued{};
        std::atomic<bool> g_dataLoaded{};
        std::atomic<std::uint64_t> g_ticksQueued{};
        std::atomic<std::uint64_t> g_ticksExecuted{};
        enum class LifecycleGate : std::uint8_t
        {
            NoTick, TaskQueued, MainMenu, LookupNull, TargetMismatch, PreVisit,
            NotAttached, LandMissing, LandParentMismatch, LandDataMissing,
            WaitingReaders, Stable
        };
        std::atomic<LifecycleGate> g_lastGate{ LifecycleGate::NoTick };
        // Only Tick reads game memory to construct this bounded immutable
        // diagnostic. The scheduler/terminal path reads the atomic cache.
        std::atomic<std::shared_ptr<const std::string>> g_targetCheck{};
        std::atomic<bool> g_resolverAttempted{};
        std::atomic<bool> g_resolverInvoked{};
        std::atomic<std::uintptr_t> g_resolverWorld{};
        std::atomic<std::uintptr_t> g_resolverTES{};
        std::atomic<std::shared_ptr<const std::string>> g_resolverReturned{};
        std::mutex g_mutex;
        std::mutex g_outputMutex;
        bool g_captureOpen{};
        std::uint64_t g_ordinal{};
        std::uint64_t g_operationId{};
        std::size_t g_eventCount{};
        std::size_t g_eventBytes{};
        std::size_t g_payloadBytes{};
        std::vector<std::string> g_events;

        struct Counters
        {
            std::uint64_t readerEntries{}, readerReturns{};
            std::uint64_t seekEntries{}, seekReturns{};
            std::uint64_t readEntries{}, readReturns{}, successfulReads{};
            std::uint64_t active{};
        } g_counts;

        std::string Quote(std::string_view text)
        {
            std::string out{ "\"" };
            for (const unsigned char c : text) {
                if (c == '"' || c == '\\') {
                    out.push_back('\\');
                    out.push_back(static_cast<char>(c));
                } else if (c < 0x20u) {
                    fmt::format_to(std::back_inserter(out), "\\u{:04x}", c);
                } else {
                    out.push_back(static_cast<char>(c));
                }
            }
            out.push_back('"');
            return out;
        }

        std::string Id(std::uint32_t value) { return Quote(fmt::format("0x{:08X}", value)); }
        std::string Ptr(std::uintptr_t value) { return Quote(fmt::format("0x{:016X}", value)); }
        std::string Boolean(bool value) { return value ? "true" : "false"; }
        std::string Tag(std::uint32_t value)
        {
            std::array<char, 4> text{};
            std::memcpy(text.data(), &value, text.size());
            return Quote(std::string_view(text.data(), text.size()));
        }

        bool Copy(std::uintptr_t address, void* destination, std::size_t size) noexcept
        {
            if (address == 0u || address > UINTPTR_MAX - size) { return false; }
            SIZE_T read{};
            return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                       destination, size, &read) != FALSE && read == size;
        }

        template <class T>
        T At(std::uintptr_t address)
        {
            T value{};
            if (!Copy(address, &value, sizeof(value))) {
                throw std::runtime_error("snapshot-memory-unreadable");
            }
            return value;
        }

        template <class F>
        void Observe(F&& function) noexcept
        {
            try { function(); }
            catch (...) { g_failure.store(true, std::memory_order_release); }
        }

        struct HashHandles
        {
            BCRYPT_ALG_HANDLE algorithm{};
            BCRYPT_HASH_HANDLE hash{};
            std::vector<std::byte> object;
            ~HashHandles()
            {
                if (hash) { BCryptDestroyHash(hash); }
                if (algorithm) { BCryptCloseAlgorithmProvider(algorithm, 0u); }
            }
        };

        std::string Hash(std::span<const std::byte> bytes)
        {
            HashHandles handles;
            DWORD objectSize{}, returned{};
            if (BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0u) != 0 ||
                BCryptGetProperty(handles.algorithm, BCRYPT_OBJECT_LENGTH,
                    reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize), &returned, 0u) != 0 ||
                objectSize == 0u || bytes.size() > ULONG_MAX) {
                throw std::runtime_error("sha256-provider-refused");
            }
            handles.object.resize(objectSize);
            std::array<BYTE, 32> digest{};
            if (BCryptCreateHash(handles.algorithm, &handles.hash,
                    reinterpret_cast<PUCHAR>(handles.object.data()), objectSize, nullptr, 0u, 0u) != 0 ||
                (!bytes.empty() && BCryptHashData(handles.hash,
                    reinterpret_cast<PUCHAR>(const_cast<std::byte*>(bytes.data())),
                    static_cast<ULONG>(bytes.size()), 0u) != 0) ||
                BCryptFinishHash(handles.hash, digest.data(), static_cast<ULONG>(digest.size()), 0u) != 0) {
                throw std::runtime_error("sha256-failed");
            }
            std::string output;
            for (auto byte : digest) { fmt::format_to(std::back_inserter(output), "{:02x}", byte); }
            return output;
        }

        std::string MemoryHash(std::uintptr_t address, std::size_t size)
        {
            std::vector<std::byte> bytes(size);
            if (size && !Copy(address, bytes.data(), bytes.size())) {
                throw std::runtime_error("hash-memory-unreadable");
            }
            return Hash(bytes);
        }

        std::string Filename(std::uintptr_t file)
        {
            const auto name = At<std::array<char, MAX_PATH>>(file + 0x58u);
            const auto end = std::find(name.begin(), name.end(), '\0');
            if (end == name.end()) { throw std::runtime_error("filename-not-terminated"); }
            return std::string(name.begin(), end);
        }

        std::string FileIdentity(std::uintptr_t file)
        {
            if (!file) { return "null"; }
            std::array<std::uintptr_t, 16> visited{};
            auto current = file;
            std::string chain{ "[" };
            std::size_t count{};
            for (;;) {
                if (count == visited.size() || std::find(visited.begin(), visited.begin() + count, current) != visited.begin() + count) {
                    throw std::runtime_error("file-parent-chain-refused");
                }
                visited[count++] = current;
                if (count != 1u) { chain += ','; }
                chain += "{\"pointer\":" + Ptr(current) + ",\"name\":" + Quote(Filename(current)) + "}";
                const auto parent = At<std::uintptr_t>(current + 8u);
                if (!parent) { break; }
                current = parent;
            }
            chain += ']';
            return "{\"pointer\":" + Ptr(file) + ",\"name\":" + Quote(Filename(file)) +
                ",\"parent_chain\":" + chain + ",\"normalized_parent_pointer\":" + Ptr(current) +
                ",\"normalized_parent_name\":" + Quote(Filename(current)) + "}";
        }

        std::string Sources(std::uintptr_t form)
        {
            const auto array = At<std::uintptr_t>(form + 8u);
            if (!array) { return "[]"; }
            const auto data = At<std::uintptr_t>(array);
            const auto count = At<std::uint32_t>(array + 8u);
            if (count > kMaximumSources || (count && !data)) {
                throw std::runtime_error("source-array-bound-refused");
            }
            std::string output{ "[" };
            for (std::uint32_t index = 0; index < count; ++index) {
                if (index) { output += ','; }
                auto identity = FileIdentity(At<std::uintptr_t>(data + index * sizeof(std::uintptr_t)));
                if (identity == "null") { throw std::runtime_error("null-source-file"); }
                identity.insert(1u, "\"index\":" + std::to_string(index) + ',');
                output += identity;
            }
            output += ']';
            return output;
        }

        std::string FileSnapshot(RE::TESFile* file)
        {
            const auto address = reinterpret_cast<std::uintptr_t>(file);
            auto output = FileIdentity(address);
            if (!address) { return output; }
            output.pop_back();
            const auto form = At<RE::FORM>(address + 0x284u);
            output += ",\"current_form\":{\"type\":" + Tag(form.form) +
                ",\"type_raw\":" + Id(form.form) + ",\"size\":" + std::to_string(form.length) +
                ",\"flags\":" + Id(form.flags) + ",\"runtime_form_id\":" + Id(form.formID) + "}";
            for (const auto& field : std::array<std::pair<std::string_view, std::uint32_t>, 7>{
                     { { "file_offset", 0x2A8u }, { "form_offset", 0x2ACu }, { "chunk_offset", 0x2B0u },
                       { "chunk_id", 0x29Cu }, { "chunk_size", 0x2A0u }, { "last_error", 0u }, { "record_flags", 0x438u } } }) {
                output += ',' + Quote(field.first) + ':' + std::to_string(At<std::uint32_t>(address + field.second));
            }
            return output + '}';
        }

        bool TargetCell(std::uintptr_t cell) noexcept
        {
            std::uint32_t id{}, worldId{};
            std::uintptr_t coordinates{}, world{};
            std::array<std::int32_t, 2> xy{};
            return cell && Copy(cell + 0x14u, &id, sizeof(id)) && id == g_cellId &&
                Copy(cell + 0x68u, &coordinates, sizeof(coordinates)) &&
                Copy(coordinates, xy.data(), sizeof(xy)) && xy[0] == g_cellX && xy[1] == g_cellY &&
                Copy(cell + 0x128u, &world, sizeof(world)) &&
                Copy(world + 0x14u, &worldId, sizeof(worldId)) && worldId == 0x3Cu;
        }

        std::string TargetCellDiagnostic(std::uintptr_t cell, bool matched)
        {
            std::uint32_t id{}, worldId{};
            std::uintptr_t coordinates{}, world{};
            std::array<std::int32_t, 2> xy{};
            std::uint16_t flags{};
            std::uint8_t state{};
            const bool idRead = cell && Copy(cell + 0x14u, &id, sizeof(id));
            const bool coordinatesRead = cell && Copy(cell + 0x68u, &coordinates, sizeof(coordinates));
            const bool xyRead = coordinatesRead && coordinates && Copy(coordinates, xy.data(), sizeof(xy));
            const bool worldRead = cell && Copy(cell + 0x128u, &world, sizeof(world));
            const bool worldIdRead = worldRead && world && Copy(world + 0x14u, &worldId, sizeof(worldId));
            const bool flagsRead = cell && Copy(cell + 0x40u, &flags, sizeof(flags));
            const bool stateRead = cell && Copy(cell + 0x44u, &state, sizeof(state));
            // These are separate safe reads after the actual target predicate,
            // not an atomic snapshot of mutable engine state or another gate.
            return "{\"lookup_kind\":\"typed-cell\",\"candidate_pointer\":" + Ptr(cell) +
                ",\"observed_at_tick\":" + std::to_string(g_ticksExecuted.load(std::memory_order_acquire)) +
                ",\"predicate_result\":" + Boolean(matched) +
                ",\"form_id_readable\":" + Boolean(idRead) + ",\"form_id\":" + (idRead ? Id(id) : "null") +
                ",\"form_id_matches\":" + Boolean(idRead && id == g_cellId) +
                ",\"coordinate_pointer_readable\":" + Boolean(coordinatesRead) +
                ",\"coordinate_pointer\":" + (coordinatesRead ? Ptr(coordinates) : "null") +
                ",\"coordinates_readable\":" + Boolean(xyRead) +
                ",\"x\":" + (xyRead ? std::to_string(xy[0]) : "null") +
                ",\"y\":" + (xyRead ? std::to_string(xy[1]) : "null") +
                ",\"coordinates_match\":" + Boolean(xyRead && xy[0] == g_cellX && xy[1] == g_cellY) +
                ",\"world_pointer_readable\":" + Boolean(worldRead) +
                ",\"world_pointer\":" + (worldRead ? Ptr(world) : "null") +
                ",\"world_form_id_readable\":" + Boolean(worldIdRead) +
                ",\"world_form_id\":" + (worldIdRead ? Id(worldId) : "null") +
                ",\"world_form_id_matches\":" + Boolean(worldIdRead && worldId == 0x3Cu) +
                ",\"cell_flags\":" + (flagsRead ? std::to_string(flags) : "null") +
                ",\"cell_state\":" + (stateRead ? std::to_string(state) : "null") + '}';
        }

        RE::TESObjectCELL* ResolveTargetCellOnce()
        {
            if (g_resolverAttempted.exchange(true, std::memory_order_acq_rel)) {
                throw std::runtime_error("coordinate-resolver-repeat-refused");
            }
            auto* world = RE::TESForm::LookupByID<RE::TESWorldSpace>(0x3Cu);
            g_resolverWorld.store(reinterpret_cast<std::uintptr_t>(world), std::memory_order_release);
            if (!world) { throw std::runtime_error("coordinate-resolver-no-world"); }
            auto* tes = RE::TES::GetSingleton();
            g_resolverTES.store(reinterpret_cast<std::uintptr_t>(tes), std::memory_order_release);
            if (!tes) { throw std::runtime_error("coordinate-resolver-no-tes"); }
            if (!g_resolveCell) { throw std::runtime_error("coordinate-resolver-not-attested"); }
            RE::TESObjectCELL* cell{};
            {
                // Same typed resolver and TES lock as the existing fixture
                // loaders; RAII also releases the lock on a C++ exception.
                RE::BSSpinLockGuard lock(tes->lock);
                g_resolverInvoked.store(true, std::memory_order_release);
                cell = g_resolveCell(world, g_cellX, g_cellY);
            }
            const bool matched = cell && TargetCell(reinterpret_cast<std::uintptr_t>(cell));
            g_resolverReturned.store(std::make_shared<const std::string>(
                TargetCellDiagnostic(reinterpret_cast<std::uintptr_t>(cell), matched)), std::memory_order_release);
            if (!cell) { throw std::runtime_error("coordinate-resolver-no-cell"); }
            if (!matched) { throw std::runtime_error("coordinate-resolver-target-mismatch"); }
            return cell;
        }

        bool TargetLand(RE::TESObjectLAND* land) noexcept
        {
            std::uintptr_t parent{};
            return land && Copy(reinterpret_cast<std::uintptr_t>(land) + 0x30u, &parent, sizeof(parent)) && TargetCell(parent);
        }

        std::string LandSnapshot(RE::TESObjectLAND* land, bool hashLoaded)
        {
            if (!land) { return "null"; }
            const auto address = reinterpret_cast<std::uintptr_t>(land);
            const auto loaded = At<std::uintptr_t>(address + 0x40u);
            std::string output = "{\"pointer\":" + Ptr(address) +
                ",\"form_id\":" + Id(At<std::uint32_t>(address + 0x14u)) +
                ",\"record_flags\":" + Id(At<std::uint32_t>(address + 0x10u)) +
                ",\"data_flags\":" + Id(At<std::uint32_t>(address + 0x28u)) +
                ",\"parent_cell\":" + Ptr(At<std::uintptr_t>(address + 0x30u)) +
                ",\"loaded_data\":" + Ptr(loaded) + ",\"sources\":" + Sources(address);
            if (loaded && hashLoaded) {
                // Reader assembly ev_d12191f88c8e7842558c7ed530f4955922712553510cff23b07d5cb8b637ad4b:
                // RVA 0x2A858F..0x2A859B stores (min + max) * 0.5 at +0x49C0;
                // 0x2A85CA..0x2A8695 subtracts it from the height array. The
                // CommonLib b93280e832f263dbef44e44cbe2936622a02f91a,
                // include/RE/T/TESObjectLAND.h:79, still names it unk49C0.
                output += ",\"height_sha256\":" + Quote(MemoryHash(loaded + 0x20u, 4u * 289u * sizeof(float))) +
                    ",\"alpha_sha256\":" + Quote(MemoryHash(loaded + 0x1230u, 4u * 289u * 6u)) +
                    ",\"height_offset_bits\":" + Id(At<std::uint32_t>(loaded + 0x49C0u));
            }
            return output + '}';
        }

        std::string CellSnapshot(RE::TESObjectCELL* cell)
        {
            if (!cell) { return "null"; }
            const auto address = reinterpret_cast<std::uintptr_t>(cell);
            return "{\"pointer\":" + Ptr(address) + ",\"form_id\":" + Id(At<std::uint32_t>(address + 0x14u)) +
                ",\"flags\":" + std::to_string(At<std::uint16_t>(address + 0x40u)) +
                ",\"state\":" + std::to_string(At<std::uint8_t>(address + 0x44u)) +
                ",\"sources\":" + Sources(address) + "}";
        }

        std::string Base(std::string_view event, std::uint64_t ordinal)
        {
            return "{\"event\":" + Quote(event) + ",\"schema\":1,\"mode\":" + Quote(kMode) +
                ",\"contract\":" + Quote(kContract) + ",\"run_id\":" + Quote(g_runId) +
                ",\"ordinal\":" + std::to_string(ordinal) +
                ",\"target\":{\"worldspace_form_id\":\"0x0000003C\",\"cell_form_id\":" + Id(g_cellId) +
                ",\"x\":" + std::to_string(g_cellX) + ",\"y\":" + std::to_string(g_cellY) + "}";
        }

        void Event(std::string_view name, const std::string& body)
        {
            std::lock_guard lock(g_mutex);
            if (g_terminal.load(std::memory_order_acquire)) { return; }
            auto line = Base(name, ++g_ordinal) + ',' + body + '}';
            if (g_eventCount >= kMaximumEvents || line.size() > kMaximumEventBytes - g_eventBytes) {
                g_overflow.store(true, std::memory_order_release);
                return;
            }
            ++g_eventCount;
            g_eventBytes += line.size();
            g_events.push_back(std::move(line));
        }

        // Hold g_outputMutex across dequeue and output so a timeout thread
        // cannot log a later batch or the terminal before an earlier batch.
        void FlushEvents()
        {
            std::vector<std::string> events;
            { std::lock_guard lock(g_mutex); events.swap(g_events); }
            for (const auto& event : events) {
                try { SKSE::log::info("{}", event); }
                catch (...) { g_loggingFailure.store(true, std::memory_order_release); }
            }
        }

        void Drain() noexcept
        {
            Observe([] {
                std::lock_guard lock(g_outputMutex);
                FlushEvents();
            });
        }

        struct LastErrorRestore
        {
            DWORD value{ GetLastError() };
            ~LastErrorRestore() { SetLastError(value); }
        };
        struct ReaderContext
        {
            RE::TESObjectLAND* land{};
            ReaderContext* previous{};
            std::uint64_t entryId{};
            bool captured{};
            bool alphaRepairCalled{};
        };
        thread_local ReaderContext* g_current{};
        struct ReaderScope
        {
            ReaderContext context;
            explicit ReaderScope(RE::TESObjectLAND* land) : context{ land, g_current, 0u, false }
            {
                g_current = &context;
                if (TargetLand(land)) {
                    Observe([&] {
                        std::lock_guard lock(g_mutex);
                        if (g_captureOpen) {
                            context.captured = true;
                            context.entryId = ++g_operationId;
                            ++g_counts.readerEntries;
                            ++g_counts.active;
                        }
                    });
                }
            }
            ~ReaderScope()
            {
                if (context.captured) {
                    Observe([] { std::lock_guard lock(g_mutex); --g_counts.active; });
                }
                g_current = context.previous;
            }
        };

        std::string Pair(const ReaderContext& context, std::string_view phase)
        {
            return "\"phase\":" + Quote(phase) + ",\"entry_id\":" + std::to_string(context.entryId) +
                ",\"thread_id\":" + std::to_string(GetCurrentThreadId());
        }

        bool ReaderWrapper(RE::TESObjectLAND* land)
        {
            const auto entryMxcsr = _mm_getcsr();
            LastErrorRestore error;
            ReaderScope scope(land);
            auto& context = scope.context;
            if (context.captured) {
                Observe([&] {
                    const auto loaded = At<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(land) + 0x40u);
                    const auto initialAlpha = loaded ? Quote(MemoryHash(loaded + 0x1230u, 4u * 289u * 6u)) : "null";
                    Event("land-supplier-reader-v1", Pair(context, "entry") + ",\"mxcsr\":" + Id(entryMxcsr) +
                        ",\"initial_alpha_sha256\":" + initialAlpha + ",\"land\":" + LandSnapshot(land, false));
                });
            }
            SetLastError(error.value);
            const bool result = g_reader(land);
            const auto returnMxcsr = _mm_getcsr();
            error.value = GetLastError();
            if (context.captured) {
                Observe([&] {
                    { std::lock_guard lock(g_mutex); ++g_counts.readerReturns; }
                    Event("land-supplier-reader-v1", Pair(context, "return") + ",\"result\":" + Boolean(result) +
                        ",\"mxcsr\":" + Id(returnMxcsr) + ",\"alpha_repair_called\":" + Boolean(context.alphaRepairCalled) +
                        ",\"land\":" + LandSnapshot(land, true));
                });
            }
            return result;
        }

        void AlphaRepairWrapper(RE::TESObjectLAND* land)
        {
            LastErrorRestore error;
            auto* context = g_current;
            if (context && context->captured && context->land == land) {
                context->alphaRepairCalled = true;
            }
            SetLastError(error.value);
            g_alphaRepair(land);
            error.value = GetLastError();
        }

        bool SeekWrapper(RE::TESFile* file, std::uint32_t offset)
        {
            LastErrorRestore error;
            auto* context = g_current;
            std::uint64_t operation{};
            const bool capture = context && context->captured;
            if (capture) {
                Observe([&] {
                    { std::lock_guard lock(g_mutex); operation = ++g_operationId; ++g_counts.seekEntries; }
                    Event("land-supplier-seek-v1", Pair(*context, "entry") + ",\"seek_id\":" + std::to_string(operation) +
                        ",\"requested_offset\":" + std::to_string(offset) + ",\"file\":" + FileSnapshot(file));
                });
            }
            SetLastError(error.value);
            const bool result = g_seek(file, offset);
            error.value = GetLastError();
            if (capture) {
                Observe([&] {
                    { std::lock_guard lock(g_mutex); ++g_counts.seekReturns; }
                    Event("land-supplier-seek-v1", Pair(*context, "return") + ",\"seek_id\":" + std::to_string(operation) +
                        ",\"requested_offset\":" + std::to_string(offset) + ",\"result\":" + Boolean(result) +
                        ",\"file\":" + FileSnapshot(file));
                });
            }
            return result;
        }

        template <std::uint32_t Site>
        bool ReadWrapper(RE::TESFile* file, void* buffer, std::uint32_t size)
        {
            LastErrorRestore error;
            auto* context = g_current;
            const bool capture = context && context->captured;
            std::uint64_t operation{};
            std::uint32_t tag{};
            std::uint32_t chunkSize{};
            if (capture) {
                Observe([&] {
                    { std::lock_guard lock(g_mutex); operation = ++g_operationId; ++g_counts.readEntries; }
                    tag = At<std::uint32_t>(reinterpret_cast<std::uintptr_t>(file) + 0x29Cu);
                    chunkSize = At<std::uint32_t>(reinterpret_cast<std::uintptr_t>(file) + 0x2A0u);
                    if (size > kMaximumPayload || chunkSize > kMaximumPayload) { g_overflow.store(true, std::memory_order_release); }
                    Event("land-supplier-read-v1", Pair(*context, "entry") + ",\"read_id\":" + std::to_string(operation) +
                        ",\"callsite_rva\":" + Id(Site) + ",\"requested_size\":" + std::to_string(size) +
                        ",\"subrecord_tag\":" + Tag(tag) + ",\"file\":" + FileSnapshot(file));
                });
            }
            SetLastError(error.value);
            const bool result = g_read(file, buffer, size);
            error.value = GetLastError();
            if (capture) {
                Observe([&] {
                    // Native ReadData treats request zero as the complete chunk.
                    // A short positive request reserves its final byte for NUL.
                    // An empty chunk succeeds without touching the destination.
                    const bool truncated = size != 0u && size < chunkSize;
                    const std::uint32_t copiedSize = truncated ? size - 1u : chunkSize;
                    const std::uint32_t outputSize = truncated ? size : copiedSize;
                    bool hashAllowed{};
                    {
                        std::lock_guard lock(g_mutex);
                        ++g_counts.readReturns;
                        if (result) {
                            ++g_counts.successfulReads;
                            hashAllowed = copiedSize <= kMaximumPayload && copiedSize <= kMaximumPayloadTotal - g_payloadBytes;
                            if (hashAllowed) { g_payloadBytes += copiedSize; }
                            else { g_overflow.store(true, std::memory_order_release); }
                        }
                    }
                    auto body = Pair(*context, "return") + ",\"read_id\":" + std::to_string(operation) +
                        ",\"callsite_rva\":" + Id(Site) + ",\"requested_size\":" + std::to_string(size) +
                        ",\"subrecord_tag\":" + Tag(tag) + ",\"result\":" + Boolean(result) +
                        ",\"file\":" + FileSnapshot(file);
                    if (result) {
                        body += ",\"copied_size\":" + std::to_string(copiedSize) +
                            ",\"output_size\":" + std::to_string(outputSize) + ",\"truncated\":" + Boolean(truncated);
                        if (hashAllowed) {
                            body += ",\"payload_sha256\":" + Quote(MemoryHash(reinterpret_cast<std::uintptr_t>(buffer), copiedSize));
                        }
                    }
                    Event("land-supplier-read-v1", body);
                });
            }
            return result;
        }

        bool ExecutableWindow(std::uintptr_t address, std::size_t size)
        {
            if (address > UINTPTR_MAX - size) { return false; }
            const auto end = address + size;
            while (address < end) {
                MEMORY_BASIC_INFORMATION info{};
                if (!VirtualQuery(reinterpret_cast<void*>(address), &info, sizeof(info)) ||
                    info.State != MEM_COMMIT || info.Type != MEM_IMAGE ||
                    reinterpret_cast<std::uintptr_t>(info.AllocationBase) != g_base ||
                    (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u) { return false; }
                const auto protection = info.Protect & 0xFFu;
                if (protection != PAGE_EXECUTE_READ && protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY) { return false; }
                const auto region = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
                if (region > UINTPTR_MAX - info.RegionSize || region + info.RegionSize <= address) { return false; }
                address = region + info.RegionSize;
            }
            return true;
        }

        void CheckCall(std::uint32_t site, std::uint32_t target)
        {
            const auto bytes = At<std::array<std::uint8_t, 5>>(g_base + site);
            std::int32_t displacement{};
            std::memcpy(&displacement, bytes.data() + 1u, sizeof(displacement));
            const auto observed = static_cast<std::int64_t>(site) + 5 + displacement;
            if (bytes[0] != 0xE8u || observed != target) { throw std::runtime_error("call-opcode-target-refused"); }
        }

        void Preflight()
        {
            g_windows = "[";
            for (std::size_t index = 0; index < kWindows.size(); ++index) {
                const auto& window = kWindows[index];
                if (!ExecutableWindow(g_base + window.rva, window.size)) { throw std::runtime_error("code-window-protection-refused"); }
                const auto actual = MemoryHash(g_base + window.rva, window.size);
                if (actual != window.sha256) { throw std::runtime_error("code-window-hash-refused"); }
                if (index) { g_windows += ','; }
                g_windows += "{\"rva\":" + Id(window.rva) + ",\"size\":" + std::to_string(window.size) +
                    ",\"expected_sha256\":" + Quote(window.sha256) + ",\"actual_sha256\":" + Quote(actual) + ",\"match\":true}";
            }
            g_windows += ']';
            CheckCall(0x2A7A1Eu, 0x2A7A70u);
            CheckCall(0x2A7C31u, 0x1C8190u);
            // The repair call is inside the attested deferred-reader window.
            CheckCall(0x2A8A25u, 0x2A5730u);
            for (const auto site : kReadSites) { CheckCall(site, 0x1C8640u); }
            REL::Relocation<ResolveCell> resolveCell{ REL::ID(20460) };
            if (resolveCell.address() != g_base + kResolverWindow.rva ||
                !ExecutableWindow(resolveCell.address(), kResolverWindow.size)) {
                throw std::runtime_error("coordinate-resolver-address-refused");
            }
            const auto resolverHash = MemoryHash(resolveCell.address(), kResolverWindow.size);
            if (resolverHash != kResolverWindow.sha256) { throw std::runtime_error("coordinate-resolver-code-hash-refused"); }
            g_resolverPin = "{\"address_library_id\":20460,\"address_library_sha256\":\"c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452\"" +
                std::string(",\"address_library_hash_authority\":\"external-runner-full-file-validation\",\"rva\":") + Id(kResolverWindow.rva) +
                ",\"size\":" + std::to_string(kResolverWindow.size) + ",\"expected_sha256\":" + Quote(kResolverWindow.sha256) +
                ",\"actual_sha256\":" + Quote(resolverHash) + ",\"match\":true}";
            g_resolveCell = reinterpret_cast<ResolveCell*>(resolveCell.address());
        }

        void InstallCalls()
        {
            g_reader = reinterpret_cast<Reader>(g_base + 0x2A7A70u);
            g_alphaRepair = reinterpret_cast<AlphaRepair>(g_base + 0x2A5730u);
            g_seek = reinterpret_cast<Seek>(g_base + 0x1C8190u);
            g_read = reinterpret_cast<ReadData>(g_base + 0x1C8640u);
            SKSE::AllocTrampoline(512u);
            auto& trampoline = SKSE::GetTrampoline();
            trampoline.write_call<5>(g_base + 0x2A7A1Eu, ReaderWrapper);
            trampoline.write_call<5>(g_base + 0x2A7C31u, SeekWrapper);
            trampoline.write_call<5>(g_base + 0x2A7CC1u, ReadWrapper<0x2A7CC1u>);
            trampoline.write_call<5>(g_base + 0x2A7D86u, ReadWrapper<0x2A7D86u>);
            trampoline.write_call<5>(g_base + 0x2A7E5Fu, ReadWrapper<0x2A7E5Fu>);
            trampoline.write_call<5>(g_base + 0x2A7EEFu, ReadWrapper<0x2A7EEFu>);
            trampoline.write_call<5>(g_base + 0x2A7F42u, ReadWrapper<0x2A7F42u>);
            trampoline.write_call<5>(g_base + 0x2A874Bu, ReadWrapper<0x2A874Bu>);
            trampoline.write_call<5>(g_base + 0x2A87F1u, ReadWrapper<0x2A87F1u>);
            trampoline.write_call<5>(g_base + 0x2A88F5u, ReadWrapper<0x2A88F5u>);
            trampoline.write_call<5>(g_base + 0x2A8A25u, AlphaRepairWrapper);
        }

        std::string CounterJson(const Counters& counts)
        {
            return fmt::format("\"reader_entries\":{},\"reader_returns\":{},\"seek_entries\":{},\"seek_returns\":{},\"read_entries\":{},\"read_returns\":{},\"successful_reads\":{},\"active_target_readers\":{}",
                counts.readerEntries, counts.readerReturns, counts.seekEntries, counts.seekReturns,
                counts.readEntries, counts.readReturns, counts.successfulReads, counts.active);
        }

        std::string_view GateName(LifecycleGate gate)
        {
            constexpr std::array<std::string_view, 12> names{
                "no-tick", "task-queued", "main-menu", "lookup-null", "target-mismatch", "pre-visit",
                "not-attached", "land-missing", "land-parent-mismatch", "land-data-missing",
                "waiting-readers", "stable"
            };
            return names[static_cast<std::size_t>(gate)];
        }

        void Finish(bool complete, std::string_view reason) noexcept
        {
            if (g_terminal.exchange(true, std::memory_order_acq_rel)) { return; }
            Observe([&] {
                std::lock_guard outputLock(g_outputMutex);
                Counters counters;
                { std::lock_guard lock(g_mutex); g_captureOpen = false; }
                FlushEvents();
                std::uint64_t ordinal;
                { std::lock_guard lock(g_mutex); ordinal = ++g_ordinal; counters = g_counts; }
                if (complete && (g_failure.load() || g_overflow.load() || g_loggingFailure.load() || counters.active ||
                        counters.readerEntries != counters.readerReturns || counters.seekEntries != counters.seekReturns ||
                        counters.readEntries != counters.readReturns)) {
                    complete = false;
                    reason = "capture-integrity-refused";
                }
                // Read executed before queued: each task submission increments
                // queued before AddTask can make its callback runnable.
                const auto executed = g_ticksExecuted.load(std::memory_order_acquire);
                const auto queued = g_ticksQueued.load(std::memory_order_acquire);
                const auto targetCheck = g_targetCheck.load(std::memory_order_acquire);
                const auto resolverReturned = g_resolverReturned.load(std::memory_order_acquire);
                auto line = Base("land-supplier-terminal-v1", ordinal) + ",\"status\":" + Quote(complete ? "complete" : "refused") +
                    ",\"reason\":" + Quote(reason) + ',' + CounterJson(counters) +
                    ",\"overflow\":" + Boolean(g_overflow.load()) + ",\"logging_failure\":" + Boolean(g_loggingFailure.load()) +
                    ",\"observation_failure\":" + Boolean(g_failure.load()) +
                    ",\"ticks_queued\":" + std::to_string(queued) + ",\"ticks_executed\":" + std::to_string(executed) +
                    ",\"last_gate\":" + Quote(GateName(g_lastGate.load(std::memory_order_acquire))) +
                    ",\"target_check\":" + (targetCheck ? *targetCheck : "null") +
                    ",\"cell_resolver_pin\":" + (g_resolverPin.empty() ? "null" : g_resolverPin) +
                    ",\"cell_resolver\":{\"attempted\":" + Boolean(g_resolverAttempted.load(std::memory_order_acquire)) +
                    ",\"invoked\":" + Boolean(g_resolverInvoked.load(std::memory_order_acquire)) +
                    ",\"trigger\":\"typed-global-cell-lookup-null\",\"world_pointer\":" + Ptr(g_resolverWorld.load(std::memory_order_acquire)) +
                    ",\"tes_pointer\":" + Ptr(g_resolverTES.load(std::memory_order_acquire)) +
                    ",\"returned_cell\":" + (resolverReturned ? *resolverReturned : "null") + '}' +
                    ",\"elapsed_ms\":" + std::to_string(GetTickCount64() - g_startedAt) + '}';
                try { SKSE::log::info("{}", line); }
                catch (...) { g_loggingFailure.store(true, std::memory_order_release); }
            });
        }

        std::string PluginIdentity()
        {
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!data || data->GetLoadedModCount() != 5u || data->GetLoadedLightModCount() != 0u) {
                throw std::runtime_error("five-master-load-order-required");
            }
            constexpr std::array<std::string_view, 5> names{
                "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm"
            };
            std::string output{ "[" };
            for (std::size_t index = 0; index < names.size(); ++index) {
                const auto file = reinterpret_cast<std::uintptr_t>(data->GetLoadedMods()[index]);
                const auto name = Filename(file);
                if (_stricmp(name.c_str(), std::string(names[index]).c_str()) != 0) {
                    throw std::runtime_error("five-master-order-refused");
                }
                if (index) { output += ','; }
                output += "{\"index\":" + std::to_string(index) + ",\"name\":" + Quote(name) +
                    ",\"compile_index\":" + std::to_string(At<std::uint8_t>(file + 0x478u)) +
                    ",\"light_index\":" + std::to_string(At<std::uint16_t>(file + 0x47Au)) +
                    ",\"flags\":" + Id(At<std::uint32_t>(file + 0x438u)) + '}';
            }
            return output + ']';
        }

        void StartRecord()
        {
            std::array<char, 32768> path{};
            const auto length = GetModuleFileNameA(nullptr, path.data(), static_cast<DWORD>(path.size()));
            if (!length || length >= path.size()) { throw std::runtime_error("image-path-refused"); }
            Event("land-supplier-start-v1", "\"original_image_sha256\":" + Quote(kOriginalImage) +
                ",\"image_hash_authority\":\"external-runner-full-file-validation\",\"derived_image_sha256\":" + Quote(kDerivedImage) +
                ",\"runtime_version\":\"1.6.1170.0\",\"image_path\":" + Quote(std::string_view(path.data(), length)) +
                ",\"plugins\":" + PluginIdentity() + ",\"code_windows\":" + g_windows +
                ",\"cell_resolver_pin\":" + g_resolverPin +
                ",\"limitations\":[\"earlier-record-admission-sequence-not-traced\",\"reads-before-data-loaded-start-not-captured\",\"only-initializer-call-to-deferred-reader-traced\",\"reader-return-or-mask8-is-not-proof-of-terrain-read\",\"stream-form-id-is-translated-not-raw-serialized-id\",\"stable-snapshots-do-not-prove-global-worker-quiescence\"]");
        }

        void Tick()
        {
            if (g_terminal.load(std::memory_order_acquire)) { return; }
            g_ticksExecuted.fetch_add(1u, std::memory_order_acq_rel);
            Drain();
            if (g_failure.load() || g_overflow.load() || g_loggingFailure.load()) { Finish(false, "capture-integrity-refused"); return; }
            if (GetTickCount64() - g_startedAt > kTimeBudget) { Finish(false, "lifecycle-timeout"); return; }
            try {
                static bool moved{};
                static bool mainMenuSeen{};
                static ULONGLONG stableSince{};
                static std::uint64_t previousOperation{};
                static std::string previous;
                static bool candidateObserved{};
                static std::uintptr_t previousCandidate{};
                static bool previousMatch{};
                static RE::TESObjectCELL* resolvedCell{};
                if (!mainMenuSeen) {
                    g_lastGate.store(LifecycleGate::MainMenu, std::memory_order_release);
                    auto* ui = RE::UI::GetSingleton();
                    mainMenuSeen = ui && ui->IsMenuOpen(RE::MainMenu::MENU_NAME);
                    if (!mainMenuSeen) { return; }
                }
                auto* cell = resolvedCell ? resolvedCell : RE::TESForm::LookupByID<RE::TESObjectCELL>(g_cellId);
                if (!cell) {
                    g_lastGate.store(LifecycleGate::LookupNull, std::memory_order_release);
                    g_targetCheck.store(std::make_shared<const std::string>(TargetCellDiagnostic(0u, false)), std::memory_order_release);
                    cell = ResolveTargetCellOnce();
                    resolvedCell = cell;
                }
                const auto candidate = reinterpret_cast<std::uintptr_t>(cell);
                const bool matched = cell && TargetCell(candidate);
                if (!candidateObserved || previousCandidate != candidate || previousMatch != matched) {
                    g_targetCheck.store(std::make_shared<const std::string>(TargetCellDiagnostic(candidate, matched)), std::memory_order_release);
                    candidateObserved = true;
                    previousCandidate = candidate;
                    previousMatch = matched;
                }
                if (!matched) { g_lastGate.store(LifecycleGate::TargetMismatch, std::memory_order_release); Finish(false, "target-cell-mismatch"); return; }
                if (!moved) {
                    g_lastGate.store(LifecycleGate::PreVisit, std::memory_order_release);
                    Event("land-supplier-snapshot-v1", "\"reason\":\"pre-visit\",\"cell\":" + CellSnapshot(cell) +
                        ",\"land\":" + LandSnapshot(cell->GetRuntimeData().cellLand, false));
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    if (!player || !player->CenterOnCell(cell)) { Finish(false, "center-on-cell-refused"); return; }
                    moved = true;
                    return;
                }
                auto* land = cell->GetRuntimeData().cellLand;
                // Preserve the original short-circuit gate order. Only the
                // terminal diagnostic names the first gate that stopped us.
                if (!cell->IsAttached()) { g_lastGate.store(LifecycleGate::NotAttached, std::memory_order_release); stableSince = 0u; return; }
                if (!land) { g_lastGate.store(LifecycleGate::LandMissing, std::memory_order_release); stableSince = 0u; return; }
                if (!TargetLand(land)) { g_lastGate.store(LifecycleGate::LandParentMismatch, std::memory_order_release); stableSince = 0u; return; }
                if (!land->loadedData) { g_lastGate.store(LifecycleGate::LandDataMissing, std::memory_order_release); stableSince = 0u; return; }
                Counters counters;
                std::uint64_t operation;
                { std::lock_guard lock(g_mutex); counters = g_counts; operation = g_operationId; }
                if (counters.active || !counters.readerReturns || counters.readerEntries != counters.readerReturns ||
                    counters.seekEntries != counters.seekReturns || counters.readEntries != counters.readReturns) {
                    g_lastGate.store(LifecycleGate::WaitingReaders, std::memory_order_release); stableSince = 0u; return;
                }
                g_lastGate.store(LifecycleGate::Stable, std::memory_order_release);
                const auto snapshot = "\"reason\":\"attached\",\"cell\":" + CellSnapshot(cell) + ",\"land\":" + LandSnapshot(land, true);
                if (!stableSince || previous != snapshot || previousOperation != operation) {
                    previous = snapshot;
                    previousOperation = operation;
                    stableSince = GetTickCount64();
                    return;
                }
                if (GetTickCount64() - stableSince < kStableInterval) { return; }
                {
                    std::lock_guard lock(g_mutex);
                    if (g_counts.active || g_operationId != operation || g_terminal.load()) {
                        g_lastGate.store(LifecycleGate::WaitingReaders, std::memory_order_release); stableSince = 0u; return;
                    }
                    g_captureOpen = false;
                }
                Event("land-supplier-snapshot-v1", snapshot);
                Finish(true, "bounded-observation-complete");
            } catch (const std::exception& error) { Finish(false, error.what()); }
            catch (...) { Finish(false, "lifecycle-exception"); }
        }

        void QueueTick()
        {
            if (g_terminal.load() || g_tickQueued.exchange(true)) { return; }
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) { g_tickQueued.store(false); Finish(false, "task-interface-unavailable"); return; }
            auto initial = LifecycleGate::NoTick;
            g_lastGate.compare_exchange_strong(initial, LifecycleGate::TaskQueued, std::memory_order_acq_rel);
            g_ticksQueued.fetch_add(1u, std::memory_order_acq_rel);
            try {
                tasks->AddTask([] { g_tickQueued.store(false); Tick(); });
            } catch (...) { g_ticksQueued.fetch_sub(1u, std::memory_order_acq_rel); g_tickQueued.store(false); Finish(false, "task-queue-failed"); }
        }

        void MessageHandler(SKSE::MessagingInterface::Message* message)
        {
            if (!message || message->type != SKSE::MessagingInterface::kDataLoaded || g_terminal.load() || g_dataLoaded.exchange(true)) { return; }
            try {
                StartRecord();
                { std::lock_guard lock(g_mutex); if (!g_terminal.load()) { g_captureOpen = true; } }
                Drain();
                // A separate bounded scheduler prevents a queue that is drained
                // in one frame from becoming a busy loop. Game access stays on
                // SKSE tasks; this worker only schedules and checks the clock.
                std::thread([] {
                    while (!g_terminal.load(std::memory_order_acquire)) {
                        if (GetTickCount64() - g_startedAt > kTimeBudget) { Finish(false, "lifecycle-timeout"); break; }
                        QueueTick();
                        Sleep(50u);
                    }
                }).detach();
            } catch (const std::exception& error) { Finish(false, error.what()); }
            catch (...) { Finish(false, "lifecycle-start-failed"); }
        }

        std::string Environment(const char* name)
        {
            std::array<char, 256> value{};
            const auto length = GetEnvironmentVariableA(name, value.data(), static_cast<DWORD>(value.size()));
            if (!length || length >= value.size()) { return {}; }
            return std::string(value.data(), length);
        }
    }

    bool InstallLandSupplierProbe()
    {
        g_startedAt = GetTickCount64();
        try {
            if (Environment("GRASS_ORACLE_MODE") != kMode || Environment("GRASS_ORACLE_LAND_SUPPLIER_CONTRACT") != kContract) {
                SKSE::log::critical("LAND supplier v1 requires its explicit contract");
                return false;
            }
            const auto target = Environment("GRASS_ORACLE_LAND_SUPPLIER_CASE");
            if (target == "-44,37") { g_cellId = 0x18DFu; g_cellX = -44; g_cellY = 37; }
            else if (target == "-43,36") { g_cellId = 0x18FDu; g_cellX = -43; g_cellY = 36; }
            else { SKSE::log::critical("LAND supplier v1 case must be -44,37 or -43,36"); return false; }
            g_runId = Environment("GRASS_ORACLE_LAND_SUPPLIER_RUN_ID");
            if (g_runId.empty() || g_runId.size() > 96u || !std::all_of(g_runId.begin(), g_runId.end(), [](unsigned char c) {
                    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'; })) {
                SKSE::log::critical("LAND supplier v1 run identifier refused"); return false;
            }
            g_base = REL::Module::get().base();
            g_events.reserve(kMaximumEvents);
            Preflight();
            auto* messaging = SKSE::GetMessagingInterface();
            if (!messaging || !messaging->RegisterListener(MessageHandler)) { Finish(false, "message-listener-refused"); return false; }
            // From this point the DLL must remain resident even if a later
            // patch operation fails: installed wrappers still forward calls.
            try { InstallCalls(); }
            catch (...) { Finish(false, "call-patch-installation-failed"); return true; }
            return true;
        } catch (const std::exception& error) { Finish(false, error.what()); return false; }
        catch (...) { Finish(false, "installation-exception"); return false; }
    }
}
