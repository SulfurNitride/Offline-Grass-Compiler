#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

namespace ogc
{
    // --improved-audit FILE: why Improved object avoidance kept or removed
    // grass, compared with Match NGIO's decision for the same check. Counts
    // by cause, and per cause the objects that decided it. Never changes
    // the grass.
    struct ImprovedAudit
    {
        std::map<std::string, std::uint64_t, std::less<>> counts;
        // Cause to base form ("plugin:LOCALID") to number of checks.
        std::map<std::string, std::map<std::string, std::uint64_t, std::less<>>, std::less<>> objects;

        void Add(std::string_view cause, std::uint64_t n = 1);
        void AddObject(std::string_view cause, std::string_view object);
        void Merge(const ImprovedAudit& other);
    };

    // The run's total. Each cell's query adds its own audit when it is
    // destroyed; safe from any thread.
    void CollectImprovedAudit(const ImprovedAudit& audit);
    [[nodiscard]] ImprovedAudit ImprovedAuditTotal();

    // Base object (lower-case plugin, local id) to its model path.
    using ImprovedAuditModels = std::map<std::pair<std::string, std::uint32_t>, std::string>;

    // JSON: {"counts": {cause: n}, "objects": {cause: [[n, object, model]]}},
    // each cause's objects most first, at most 200.
    void WriteImprovedAudit(std::ostream& out, const ImprovedAudit& audit,
        const ImprovedAuditModels& models);
}
