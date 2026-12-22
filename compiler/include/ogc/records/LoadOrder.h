#pragma once

#include "ogc/records/PluginScanner.h"

#include <atomic>
#include <cstddef>
#include <memory>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ogc
{
    // Canonical plugin identity used by FormKey/load-order resolution.
    [[nodiscard]] std::string NormalizePluginName(std::string_view name);

    enum class PluginStyle
    {
        full,
        small,
    };

    struct PluginHeader
    {
        std::string name;
        PluginStyle style{ PluginStyle::full };
        std::vector<std::string> masters;
    };

    struct FormKey
    {
        std::string plugin;
        std::uint32_t localId{};

        [[nodiscard]] bool operator==(const FormKey&) const = default;
    };

    struct ResolvedRecord
    {
        FormKey key;
        std::size_t pluginIndex{};
        std::size_t recordIndex{};
        bool deleted{};
    };

    template <class T>
    struct LoadOrderResult
    {
        T value;
        std::string error;

        [[nodiscard]] explicit operator bool() const noexcept
        {
            return error.empty();
        }
    };

    // How ResolveReference treats a master index past the source plugin's
    // own index (below the runtime-only FE/FF range).
    enum class OutOfRangeMasterPolicy
    {
        reject,
        // Resolve to the source plugin, as ResolveRecord does for records,
        // and count it (Inference: the engine treats such FormIDs as the
        // plugin's own).
        resolveToSource,
    };

    class FormIdResolver
    {
    public:
        struct PluginContext
        {
            std::string current;
            std::vector<std::string> full;
            std::vector<std::string> small;
        };

        struct RuntimePluginContext
        {
            std::string name;
            PluginStyle style{ PluginStyle::full };
            std::uint32_t index{};
        };

        [[nodiscard]] static LoadOrderResult<FormIdResolver> Create(
            std::span<const PluginHeader> plugins);

        [[nodiscard]] LoadOrderResult<FormKey> ResolveRecord(
            std::size_t sourcePluginIndex,
            std::uint32_t rawFormId) const;
        [[nodiscard]] LoadOrderResult<std::optional<FormKey>> ResolveReference(
            std::size_t sourcePluginIndex,
            std::uint32_t rawFormId,
            OutOfRangeMasterPolicy policy = OutOfRangeMasterPolicy::reject) const;
        [[nodiscard]] LoadOrderResult<std::uint32_t> EncodeRuntimeFormId(
            const FormKey& key) const;
        // The runtime index and style of a plugin, by name (any case).
        [[nodiscard]] std::optional<RuntimePluginContext> RuntimePlugin(
            std::string_view name) const;
        [[nodiscard]] std::size_t PluginCount() const noexcept;
        // References resolved under OutOfRangeMasterPolicy::resolveToSource,
        // per source plugin.
        [[nodiscard]] std::uint64_t OutOfRangeReferences(
            std::size_t sourcePluginIndex) const noexcept;
        [[nodiscard]] std::string_view SnapshotDescriptor() const noexcept;

    private:
        std::vector<PluginContext> contexts_;
        std::vector<RuntimePluginContext> runtimeContexts_;
        std::string snapshotDescriptor_;
        std::shared_ptr<std::vector<std::atomic<std::uint64_t>>>
            outOfRangeReferences_;
    };

    [[nodiscard]] LoadOrderResult<PluginHeader> DecodePluginHeader(
        std::span<const std::byte> plugin,
        const PluginIndex& index,
        std::string name);

    [[nodiscard]] LoadOrderResult<FormKey> ResolveRecordFormKey(
        const PluginHeader& plugin,
        std::span<const PluginHeader> knownPlugins,
        std::uint32_t rawFormId);

    [[nodiscard]] LoadOrderResult<std::vector<ResolvedRecord>> ResolveWinningRecords(
        std::span<const PluginHeader> plugins,
        std::span<const PluginIndex> indexes);
}
