#pragma once

#include "ogc/LoadOrder.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace ogc
{
    // An NGIO form list ("ID:Plugin;ID:Plugin"), resolved against the load
    // order as NGIO-NG 0173e22 src/Util.cpp:257-410 CachedFormList::TryParse
    // does. Membership is by runtime FormID (CachedFormList::Contains).
    struct NgioFormList
    {
        std::unordered_set<std::uint32_t> runtimeIds;
        // Entries NGIO would skip, with the reason.
        std::vector<std::string> warnings;
    };

    [[nodiscard]] NgioFormList ParseNgioFormList(
        std::string_view text,
        const FormIdResolver& resolver,
        const std::function<bool(const FormKey&)>& formExists);

    struct NgioCollisionLayersResult
    {
        std::uint64_t mask{};
        // Set when NGIO's std::stoi would throw (NGIO fails to start).
        std::string error;
    };

    // Ray-cast-collision-layers, as RaycastHelper.cpp:491-503 at 0173e22.
    [[nodiscard]] NgioCollisionLayersResult ParseNgioCollisionLayers(
        std::string_view text);
}
