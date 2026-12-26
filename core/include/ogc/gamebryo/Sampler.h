// Where the game's main thread spends its time: some 500 times a second the thread is
// stopped, and its place and the callers found on its stack are written to samples.bin;
// modules.txt says where each program file lies. scripts/oblivion-profile.py and
// scripts/new-vegas-profile.py name the functions.
#pragma once

#include <Windows.h>
#include <Psapi.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace sampler
{
    constexpr std::uint32_t kCode = 0x00401000;
    inline std::uint32_t codeEnd;
    // The game's functions keep ebp as the start of their frame: follow that. If not, every
    // return address on the stack is written, old ones too.
    inline bool followFrames;
    constexpr unsigned kCallers = 62, kStack = 3000;  // dwords looked at

    struct Sample
    {
        std::uint32_t label;  // how many labels were set before
        std::uint32_t frame;
        std::uint32_t at;
        std::uint32_t callers[kCallers];  // innermost first; 0 ends them
    };

    inline HANDLE thread;
    inline FILE* file;
    inline std::uint32_t stackEnd;
    inline std::atomic<std::uint32_t> labels, frame;

    // Whether the instruction before `address` is a call.
    inline bool AfterCall(std::uint32_t address)
    {
        if (address < kCode + 7 || address >= codeEnd) {
            return false;
        }
        const auto* code = reinterpret_cast<const std::uint8_t*>(address);
        const auto indirect = [&](int size) { return code[-size] == 0xFF && (code[-size + 1] & 0x38) == 0x10; };
        return code[-5] == 0xE8 || indirect(2) || indirect(3) || indirect(6) || indirect(7);
    }

    inline DWORD WINAPI Run(void*)
    {
        static std::uint32_t stack[kStack];
        for (;;) {
            Sleep(2);
            if (SuspendThread(thread) == DWORD(-1)) {
                return 0;
            }
            CONTEXT context{};
            context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
            // Nothing here may take a lock that the stopped thread holds.
            const bool known = GetThreadContext(thread, &context) != 0;
            unsigned count = 0;
            if (known && context.Esp < stackEnd) {
                count = (stackEnd - context.Esp) / 4;
                count = count < kStack ? count : kStack;
                std::memcpy(stack, reinterpret_cast<const void*>(context.Esp), count * 4);
            }
            ResumeThread(thread);
            if (!known) {
                continue;
            }
            Sample sample{ labels, frame, context.Eip, {} };
            unsigned found = 0;
            // stack[i] is a frame: the caller's frame, which lies further up, and the return address.
            const auto frameAt = [&](unsigned i) {
                return i + 1 < count && stack[i] % 4 == 0 && stack[i] > context.Esp + i * 4 && stack[i] < stackEnd && AfterCall(stack[i + 1]);
            };
            if (followFrames) {
                // Other libraries may use ebp for something else: then the first frame above.
                unsigned i = (context.Ebp - context.Esp) / 4;
                if (context.Ebp < context.Esp || !frameAt(i)) {
                    for (i = 0; i < count && !frameAt(i); ++i) {}
                }
                for (; found < kCallers && frameAt(i); i = (stack[i] - context.Esp) / 4) {
                    sample.callers[found++] = stack[i + 1];
                }
            }
            for (unsigned i = 0; !followFrames && i < count && found < kCallers; ++i) {
                if (AfterCall(stack[i])) {
                    sample.callers[found++] = stack[i];
                }
            }
            std::fwrite(&sample, sizeof sample, 1, file);
            static unsigned written;
            if (++written % 64 == 0) {
                std::fflush(file);  // the test ends the game without closing files
            }
        }
    }

    // On the main thread.
    inline void Start(const std::string& folder, std::uint32_t endOfCode, bool frames)
    {
        followFrames = frames;
        codeEnd = endOfCode;
        if (FILE* list = std::fopen((folder + "\\modules.txt").c_str(), "wb")) {
            static HMODULE modules[1024];
            DWORD size = 0;
            K32EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &size);
            for (DWORD i = 0; i < size / sizeof(HMODULE) && i < 1024; ++i) {
                MODULEINFO info{};
                char name[MAX_PATH]{};
                K32GetModuleInformation(GetCurrentProcess(), modules[i], &info, sizeof info);
                K32GetModuleBaseNameA(GetCurrentProcess(), modules[i], name, sizeof name);
                std::fprintf(list, "%08X %08X %s\n", unsigned(reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll)), unsigned(info.SizeOfImage), name);
            }
            std::fclose(list);
        }
        file = std::fopen((folder + "\\samples.bin").c_str(), "wb");
        stackEnd = reinterpret_cast<std::uint32_t>(reinterpret_cast<NT_TIB*>(NtCurrentTeb())->StackBase);
        if (file && DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &thread, 0, FALSE,
                DUPLICATE_SAME_ACCESS)) {
            SetThreadPriority(CreateThread(nullptr, 0, &Run, nullptr, 0, nullptr), THREAD_PRIORITY_HIGHEST);
        }
    }
}
