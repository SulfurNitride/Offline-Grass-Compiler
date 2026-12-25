// Fixes a crash of the game when it drops a piece of distant land or objects that a thread
// is just loading, as when the camera moves fast. The game waits for the thread, but does
// not hold the loading task meanwhile. The thread takes the task out of the piece and frees
// it, and the game goes on with freed memory. Here the task is held until the game is done.
// docs/experiments/E-fnv-block-crash.md
#pragma once

#include "Engine.h"

namespace
{
    // Every place in the code of distant land and objects that drops a task.
    constexpr std::uintptr_t kDropTaskCalls[] = { 0x006F54A3, 0x006F54CB, 0x006F63FC, 0x006F6431, 0x006F65CC, 0x006F6601, 0x006F7717, 0x006FA51C };
    constexpr std::uintptr_t kDropTask = 0x0044AC40, kReleaseTask = 0x0044DD60;
    constexpr std::size_t kTaskOwners = 8;

    void __fastcall DropTask(void* manager, void*, char* task, void* parent)
    {
        auto* const owners = reinterpret_cast<volatile LONG*>(task + kTaskOwners);
        if (InterlockedIncrement(owners) == 1) {  // it is already being freed
            InterlockedDecrement(owners);
            return;
        }
        reinterpret_cast<void(__thiscall*)(void*, void*, void*)>(kDropTask)(manager, task, parent);
        reinterpret_cast<void(__thiscall*)(void*)>(kReleaseTask)(task);
    }

    bool HoldDroppedTasks()
    {
        for (const auto call : kDropTaskCalls) {
            if (Target(call) != kDropTask) return false;
        }
        for (const auto call : kDropTaskCalls) Redirect(call, reinterpret_cast<std::uintptr_t>(&DropTask));
        return true;
    }
}
