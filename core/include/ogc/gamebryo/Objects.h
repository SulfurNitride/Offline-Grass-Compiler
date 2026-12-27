// The objects grass must keep out of.
#pragma once

#include "ogc/gamebryo/World.h"

#include "ogc/assets/AssetProvider.h"
#include "ogc/collision/NgioCollisionWorld.h"

#include <functional>
#include <memory>
#include <optional>
#include <span>

namespace ogc::gamebryo
{
    struct ObjectWorld
    {
        std::unique_ptr<ogc::NgioCollisionWorld> collision;
        std::map<std::string, std::size_t> notes;  // models and shapes not used, and why
        std::map<std::string, std::size_t> missing;  // model -> references, when unread
    };

    ObjectWorld LoadObjects(const Game& game, const World& world,
        std::span<const ogc::AssetSourcePtr> assets, unsigned threads);

    // Runs work(i) for i below `count` on `threads` threads; rethrows an error.
    void Parallel(std::size_t count, unsigned threads,
        const std::function<void(std::size_t)>& work);

    // Gives freed memory back to the system: glibc keeps it for the thread that had it.
    void ReturnMemory();

    // The object this place is inside of: a roof above, and walls in at least
    // seven of eight directions, so a doorway does not matter. Grass in the
    // middle of a building or a hollow rock touches nothing. One object must do it alone: together, the objects
    // around an open yard can close it in too. Returns the object's index.
    std::optional<std::uint32_t> SealedIn(const ogc::NgioCollisionWorld& collision,
        const std::array<float, 3>& position, std::uint64_t layers);

    // The size of a grass model: New Vegas' GRAS records have empty bounds,
    // Oblivion's have none.
    std::optional<ogc::GrassObjectBounds> GrassBounds(const Game& game,
        std::span<const std::byte> nif);

    // The same for the largest plant of a grass type: the game gives each its own
    // size, by up to the type's height range (AddGrass), and its width with it if
    // the type scales uniformly.
    ogc::GrassObjectBounds Largest(ogc::GrassObjectBounds bounds, const ogc::GrassData& data);
}
