// Opens the archives of distant land, objects and trees in Data\Grass. The game itself
// opens only those that start with the name of an active plugin, and we have no .esp.
// Loose files of any mod win over them, so the compiler leaves loose what another mod has loose.
// docs/experiments/E-fnv-lod-archives.md
#pragma once

#include "Engine.h"

#include <string>

namespace
{
    // The game's own function. The path is below Data; 0 is for the kinds of files the
    // archive itself names; the last says that its files win over those of the archives opened
    // before it. Returns null if it is not an archive.
    constexpr std::uintptr_t kOpenArchive = 0x00AF4BE0;

    // The list the game searches, from the first archive to the last, and its lock. The
    // game puts a mod's archive behind those of all mods before it.
    struct ArchiveNode
    {
        void* archive;
        ArchiveNode* next;
    };
    ArchiveNode** const kArchives = reinterpret_cast<ArchiveNode**>(0x011F8160);
    auto* const kArchiveLock = reinterpret_cast<CRITICAL_SECTION*>(0x011F8170);

    bool MoveToFront(void* archive)
    {
        EnterCriticalSection(kArchiveLock);
        ArchiveNode* const first = *kArchives;
        ArchiveNode* at = first;
        while (at && at->archive != archive) at = at->next;
        // Only the archives move, each one node on: the list and its counts stay as they are.
        if (at) {
            for (ArchiveNode* node = first; node != at; node = node->next) std::swap(node->archive, at->archive);
        }
        LeaveCriticalSection(kArchiveLock);
        return at != nullptr;
    }

    void OpenDistantArchives()
    {
        WIN32_FIND_DATAA file;
        const auto search = FindFirstFileA("Data\\Grass\\*.bsa", &file);
        if (search == INVALID_HANDLE_VALUE) return;
        do {
            const auto name = "Grass\\" + std::string(file.cFileName);
            void* const archive = reinterpret_cast<void*(__cdecl*)(const char*, std::uint16_t, bool)>(kOpenArchive)(name.c_str(), 0, true);
            Log("%s: %s", name.c_str(), !archive ? "could not be opened" : MoveToFront(archive) ? "opened, before all others" : "opened");
        } while (FindNextFileA(search, &file));
        FindClose(search);
    }
}
