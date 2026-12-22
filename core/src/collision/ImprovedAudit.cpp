#include "ogc/collision/ImprovedAudit.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kObjectsPerCause = 200;

        std::mutex totalMutex;
        ImprovedAudit total;

        void WriteText(std::ostream& out, std::string_view text)
        {
            out << '"';
            for (const char c : text) {
                if (c == '"' || c == '\\') {
                    out << '\\' << c;
                } else if (static_cast<unsigned char>(c) < 0x20u) {
                    char escape[8];
                    std::snprintf(escape, sizeof escape, "\\u%04x", static_cast<unsigned>(c));
                    out << escape;
                } else {
                    out << c;
                }
            }
            out << '"';
        }

        std::string_view ModelOf(const ImprovedAuditModels& models, const std::string& object)
        {
            const auto colon = object.rfind(':');
            if (colon == std::string::npos) return {};
            const auto id = static_cast<std::uint32_t>(
                std::strtoul(object.c_str() + colon + 1, nullptr, 16));
            const auto found = models.find({ object.substr(0, colon), id });
            return found == models.end() ? std::string_view{} : std::string_view(found->second);
        }
    }

    void ImprovedAudit::Add(std::string_view cause, std::uint64_t n)
    {
        const auto found = counts.find(cause);
        if (found != counts.end()) {
            found->second += n;
        } else {
            counts.emplace(std::string(cause), n);
        }
    }

    void ImprovedAudit::AddObject(std::string_view cause, std::string_view object)
    {
        auto slot = objects.find(cause);
        if (slot == objects.end()) {
            slot = objects.emplace(std::string(cause),
                std::map<std::string, std::uint64_t, std::less<>>{}).first;
        }
        const auto found = slot->second.find(object);
        if (found != slot->second.end()) {
            ++found->second;
        } else {
            slot->second.emplace(std::string(object), 1u);
        }
    }

    void ImprovedAudit::Merge(const ImprovedAudit& other)
    {
        for (const auto& [cause, n] : other.counts) {
            Add(cause, n);
        }
        for (const auto& [cause, map] : other.objects) {
            auto& mine = objects[cause];
            for (const auto& [object, n] : map) {
                mine[object] += n;
            }
        }
    }

    void CollectImprovedAudit(const ImprovedAudit& audit)
    {
        const std::lock_guard lock(totalMutex);
        total.Merge(audit);
    }

    ImprovedAudit ImprovedAuditTotal()
    {
        const std::lock_guard lock(totalMutex);
        return total;
    }

    void WriteImprovedAudit(std::ostream& out, const ImprovedAudit& audit,
        const ImprovedAuditModels& models)
    {
        out << "{\"counts\":{";
        bool first = true;
        for (const auto& [cause, n] : audit.counts) {
            if (!first) out << ',';
            first = false;
            WriteText(out, cause);
            out << ':' << n;
        }
        out << "},\"objects\":{";
        first = true;
        for (const auto& [cause, map] : audit.objects) {
            std::vector<std::pair<std::uint64_t, std::string>> ranked;
            for (const auto& [object, n] : map) ranked.push_back({ n, object });
            std::sort(ranked.rbegin(), ranked.rend());
            if (ranked.size() > kObjectsPerCause) ranked.resize(kObjectsPerCause);
            if (!first) out << ',';
            first = false;
            WriteText(out, cause);
            out << ":[";
            for (std::size_t i = 0; i < ranked.size(); ++i) {
                const auto& [n, object] = ranked[i];
                out << (i ? ",[" : "[") << n << ',';
                WriteText(out, object);
                out << ',';
                WriteText(out, ModelOf(models, object));
                out << ']';
            }
            out << ']';
        }
        out << "}}\n";
    }
}
