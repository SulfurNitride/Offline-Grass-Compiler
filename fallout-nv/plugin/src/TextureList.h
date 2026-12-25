// Fixes a crash of the game (0x00A61A74) when it loads many textures at once, as after a
// fast travel, in its list of loaded textures by their file in an archive.
// - It removes a texture from the list by that file. If the list has it twice, that can be
//   the other one, and the entry of the one that is freed stays in the list.
// - It looks up a texture without the lock it takes to add and remove them.
// docs/experiments/E-fnv-texture-list-crash.md
#pragma once

#include "Engine.h"

namespace
{
    struct TextureEntry
    {
        void* texture;
        const void* file;  // in its archive; null when it is not in this list
    };
    struct TextureNode
    {
        TextureEntry* entry;
        TextureNode* next;
    };
    struct TextureList
    {
        TextureNode* buckets[0x3E9];
        std::uint32_t count;
    };

    constexpr std::uintptr_t kFindTextureCall = 0x0043C4DB, kFindTexture = 0x0043C4F0;
    // Frees an entry, after it was removed from the list; the lock is taken.
    constexpr std::uintptr_t kFreeTextureCalls[] = { 0x00A61DEC, 0x00A61F80 };
    constexpr std::uintptr_t kFreeTexture = 0x00A61890;
    TextureList** const kTextureList = reinterpret_cast<TextureList**>(0x011F4468);
    // The lock: the thread that has it and how many times, and the function that takes it.
    auto* const kTextureLock = reinterpret_cast<volatile LONG*>(0x011F4480);
    constexpr std::uintptr_t kTakeLock = 0x0040FBF0;
    constexpr std::uintptr_t kFreeMemory = 0x00AA4060, kMemory = 0x011F6238;
    unsigned wrongTextures = 0;

    void __fastcall FindTexture(void* list, void*, const void* file, void** texture)
    {
        reinterpret_cast<void(__thiscall*)(volatile LONG*, int)>(kTakeLock)(kTextureLock, 0);
        reinterpret_cast<void(__thiscall*)(void*, const void*, void**)>(kFindTexture)(list, file, texture);
        // As the game gives it back.
        if (InterlockedDecrement(kTextureLock + 1) == 0) InterlockedExchange(kTextureLock, 0);
    }

    void __fastcall FreeTexture(void* files, void*, TextureEntry* entry)
    {
        // Its file would be null had the game removed this entry and not another.
        if (entry->file && *kTextureList) {
            auto** at = &(*kTextureList)->buckets[(reinterpret_cast<std::uintptr_t>(entry->file) >> 4) % 0x3E9];
            while (*at && (*at)->entry != entry) at = &(*at)->next;
            if (TextureNode* const node = *at) {
                *at = node->next;
                --(*kTextureList)->count;
                reinterpret_cast<void(__thiscall*)(std::uintptr_t, void*)>(kFreeMemory)(kMemory, node);
                if (++wrongTextures <= 3 || wrongTextures % 100 == 0) {
                    Log("the game left a freed texture in its list; removed, %u so far", wrongTextures);
                }
            }
        }
        reinterpret_cast<void(__thiscall*)(void*, TextureEntry*)>(kFreeTexture)(files, entry);
    }

    bool RepairTextureList()
    {
        if (Target(kFindTextureCall) != kFindTexture) return false;
        for (const auto call : kFreeTextureCalls) {
            if (Target(call) != kFreeTexture) return false;
        }
        Redirect(kFindTextureCall, reinterpret_cast<std::uintptr_t>(&FindTexture));
        for (const auto call : kFreeTextureCalls) Redirect(call, reinterpret_cast<std::uintptr_t>(&FreeTexture));
        return true;
    }
}
