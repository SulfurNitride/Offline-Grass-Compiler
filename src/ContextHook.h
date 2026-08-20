#pragma once

#include "PCH.h"

#include <xbyak/xbyak.h>

namespace grass_oracle::context_hook
{
    namespace detail
    {
        inline void Execute(
            CONTEXT* context,
            void (*callback)(CONTEXT&),
            void* internalResume,
            void* publicResume)
        {
            auto* saved = reinterpret_cast<DWORD64*>(
                reinterpret_cast<std::uint8_t*>(context) + sizeof(CONTEXT));
            if (saved[0] == 0) {
                saved += 1;
            } else {
                saved += 2;
            }

            context->EFlags = static_cast<DWORD>(saved[0]);
            context->Rcx = saved[1];
            context->Rax = saved[2];
            context->Rsp = saved[3];
            context->Rip = reinterpret_cast<DWORD64>(publicResume);

            struct HookState
            {
                void* internalResume;
                void* publicResume;
            };
            static thread_local std::vector<HookState> hookStack;
            const bool remapResume = internalResume != publicResume;
            if (remapResume) {
                hookStack.push_back({ internalResume, publicResume });
            }

            callback(*context);

            if (remapResume) {
                const auto state = hookStack.back();
                hookStack.pop_back();
                if (context->Rip ==
                    reinterpret_cast<DWORD64>(state.publicResume)) {
                    context->Rip =
                        reinterpret_cast<DWORD64>(state.internalResume);
                }
            }
            RtlRestoreContext(context, nullptr);
        }
    }

    // Adapted from CommonLibSSE-NG's MIT-licensed SKSE/ContextHook.h. The
    // negative include size runs the displaced straight-line instruction bytes
    // after the callback, then resumes at the original address.
    inline bool Install(
        std::uintptr_t patchAddress,
        int patchSize,
        void (*callback)(CONTEXT&),
        int includeSize)
    {
        if (patchSize < 5 || includeSize >= 0 || -includeSize != patchSize) {
            SKSE::log::critical(
                "Context hook rejected: patch-size={} include-size={}",
                patchSize,
                includeSize);
            return false;
        }

        const auto copiedSize = static_cast<std::size_t>(-includeSize);
        std::vector<std::uint8_t> displaced(copiedSize);
        std::memcpy(
            displaced.data(),
            reinterpret_cast<const void*>(patchAddress),
            displaced.size());

        static const auto captureContext = reinterpret_cast<std::uint64_t>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlCaptureContext"));
        if (captureContext == 0) {
            SKSE::log::critical("Could not resolve RtlCaptureContext");
            return false;
        }

        const auto buildStub = [&](
                                   Xbyak::CodeGenerator& generator,
                                   void* internalResume,
                                   void* publicResume) {
            using namespace Xbyak::util;
            Xbyak::Label aligned;
            generator.push(rsp);
            generator.push(rax);
            generator.push(rcx);
            generator.pushfq();
            generator.xor_(rax, rax);
            generator.push(rax);
            generator.mov(rax, rsp);
            generator.and_(rax, -16);
            generator.cmp(rax, rsp);
            generator.je(aligned, Xbyak::CodeGenerator::T_SHORT);
            generator.mov(rax, 1);
            generator.push(rax);
            generator.L(aligned);
            generator.sub(rsp, sizeof(CONTEXT));
            generator.mov(rcx, rsp);
            generator.mov(rax, captureContext);
            generator.call(rax);
            generator.mov(rcx, rsp);
            generator.sub(rsp, 0x20);
            generator.mov(rdx, reinterpret_cast<std::uint64_t>(callback));
            generator.mov(
                r8,
                reinterpret_cast<std::uint64_t>(internalResume));
            generator.mov(
                r9,
                reinterpret_cast<std::uint64_t>(publicResume));
            generator.mov(
                rax,
                reinterpret_cast<std::uint64_t>(&detail::Execute));
            generator.call(rax);
            generator.ready();
        };

        std::size_t stubSize = 0;
        {
            Xbyak::CodeGenerator sizer;
            const auto sentinel = reinterpret_cast<void*>(
                static_cast<std::uintptr_t>(0xDEADBEEFDEADBEEFull));
            buildStub(sizer, sentinel, sentinel);
            stubSize = sizer.getSize();
        }

        constexpr std::size_t absoluteJumpSize = 14;
        const auto totalSize = stubSize + copiedSize + absoluteJumpSize;
        auto& trampoline = SKSE::GetTrampoline();
        auto* cave = static_cast<std::uint8_t*>(trampoline.allocate(totalSize));
        if (!cave) {
            SKSE::log::critical("Context hook trampoline allocation failed");
            return false;
        }

        auto* copiedInstructions = cave + stubSize;
        const auto resumeAddress = patchAddress + copiedSize;
        Xbyak::CodeGenerator generator(stubSize + 16, cave);
        buildStub(
            generator,
            copiedInstructions,
            reinterpret_cast<void*>(resumeAddress));

        std::memcpy(
            copiedInstructions,
            displaced.data(),
            displaced.size());
        auto* absoluteJump = copiedInstructions + copiedSize;
        const std::array<std::uint8_t, 6> jumpPrefix{ 0xFF, 0x25, 0, 0, 0, 0 };
        std::memcpy(
            absoluteJump,
            jumpPrefix.data(),
            jumpPrefix.size());
        std::memcpy(
            absoluteJump + jumpPrefix.size(),
            &resumeAddress,
            sizeof(resumeAddress));

        trampoline.write_branch<5>(
            patchAddress,
            reinterpret_cast<std::uintptr_t>(cave));
        if (patchSize > 5) {
            std::vector<std::uint8_t> nops(
                static_cast<std::size_t>(patchSize - 5),
                0x90);
            REL::safe_write(
                patchAddress + 5,
                nops.data(),
                nops.size());
        }
        return true;
    }
}

