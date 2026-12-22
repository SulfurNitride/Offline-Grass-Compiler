#include "ogc/records/LoadOrder.h"

#include "ogc/records/RecordReader.h"

#include <algorithm>
#include <unordered_map>

namespace ogc
{
    std::string NormalizePluginName(std::string_view name)
    {
        std::string result(name);
        std::ranges::transform(result, result.begin(), [](unsigned char value) {
            if (value >= static_cast<unsigned char>('A') &&
                value <= static_cast<unsigned char>('Z')) {
                value = static_cast<unsigned char>(
                    value + ('a' - 'A'));
            }
            return static_cast<char>(value);
        });
        return result;
    }

    namespace
    {
        constexpr std::uint32_t kTes4 = 0x34534554u;
        constexpr std::uint32_t kToft = 0x54464F54u;
        constexpr std::uint32_t kDeletedRecordFlag = 0x00000020u;
        constexpr std::uint32_t kIgnoredRecordFlag = 0x00001000u;
        constexpr std::uint32_t kMaster = 0x5453414Du;
        constexpr std::uint32_t kSmallMasterFlag = 0x00000200u;
        constexpr std::uint32_t kSmallFormMarker = 0xFE000000u;

        std::string ReadPluginName(std::span<const std::byte> bytes)
        {
            auto length = bytes.size();
            while (length != 0 && bytes[length - 1] == std::byte{ 0 }) {
                --length;
            }
            return std::string(
                reinterpret_cast<const char*>(bytes.data()),
                length);
        }

        struct FormKeyHash
        {
            std::size_t operator()(const FormKey& key) const noexcept
            {
                const auto first = std::hash<std::string>{}(key.plugin);
                const auto second = std::hash<std::uint32_t>{}(key.localId);
                return first ^ (second + 0x9E3779B9u + (first << 6u) + (first >> 2u));
            }
        };

        using PluginLookup =
            std::unordered_map<std::string, const PluginHeader*>;

        void AppendSnapshotValue(std::string& output, std::uint64_t value)
        {
            for (std::size_t byte = 0; byte < sizeof(value); ++byte) {
                output.push_back(static_cast<char>(value & 0xFFu));
                value >>= 8u;
            }
        }

        void AppendSnapshotText(std::string& output, std::string_view value)
        {
            AppendSnapshotValue(output, value.size());
            output.append(value);
        }

        std::string BuildSnapshotDescriptor(
            std::span<const FormIdResolver::PluginContext> contexts,
            std::span<const FormIdResolver::RuntimePluginContext> runtime)
        {
            std::string output;
            AppendSnapshotValue(output, contexts.size());
            for (const auto& context : contexts) {
                AppendSnapshotText(output, context.current);
                AppendSnapshotValue(output, context.full.size());
                for (const auto& name : context.full) {
                    AppendSnapshotText(output, name);
                }
                AppendSnapshotValue(output, context.small.size());
                for (const auto& name : context.small) {
                    AppendSnapshotText(output, name);
                }
            }
            AppendSnapshotValue(output, runtime.size());
            for (const auto& context : runtime) {
                AppendSnapshotText(output, context.name);
                AppendSnapshotValue(
                    output,
                    context.style == PluginStyle::small ? 1u : 0u);
                AppendSnapshotValue(output, context.index);
            }
            return output;
        }

        // Plugin files store every FormID against one combined list: the TES4
        // MAST entries in order, then the plugin itself. A light (ESL) master
        // or a light current plugin still takes its position in that list;
        // the 0xFE light layout exists only at runtime. A record-header index
        // past the list names the current plugin (injected records).
        FormKey ResolveWithContext(
            const FormIdResolver::PluginContext& context,
            std::uint32_t rawFormId)
        {
            const auto index = (rawFormId & 0xFF000000u) >> 24u;
            return FormKey{
                index < context.full.size() ? context.full[index] : context.current,
                rawFormId & 0x00FFFFFFu,
            };
        }    }

    LoadOrderResult<FormIdResolver> FormIdResolver::Create(
        std::span<const PluginHeader> plugins)
    {
        LoadOrderResult<FormIdResolver> result{};
        PluginLookup byName;
        byName.reserve(plugins.size());
        for (const auto& plugin : plugins) {
            if (plugin.name.empty()) {
                result.error = "load order contains an empty plugin name";
                return result;
            }
            if (!byName.emplace(NormalizePluginName(plugin.name), &plugin).second) {
                result.error = "load order contains duplicate plugin names";
                return result;
            }
        }

        result.value.contexts_.reserve(plugins.size());
        result.value.runtimeContexts_.reserve(plugins.size());
        std::uint32_t nextFullIndex = 0;
        std::uint32_t nextSmallIndex = 0;
        for (const auto& plugin : plugins) {
            PluginContext context{};
            context.current = NormalizePluginName(plugin.name);
            for (const auto& masterName : plugin.masters) {
                const auto found = byName.find(NormalizePluginName(masterName));
                if (found == byName.end()) {
                    result.error = plugin.name +
                        ": plugin master is absent from the known load order: " +
                        masterName;
                    return result;
                }
                context.full.push_back(NormalizePluginName(found->second->name));
            }
            context.full.push_back(context.current);
            result.value.contexts_.push_back(std::move(context));

            auto& nextIndex = plugin.style == PluginStyle::small ?
                nextSmallIndex : nextFullIndex;
            const auto limit = plugin.style == PluginStyle::small ?
                0x1000u : 0xFEu;
            if (nextIndex >= limit) {
                result.error = plugin.style == PluginStyle::small ?
                    "load order contains more than 4096 small plugins" :
                    "load order contains more than 254 full plugins";
                return result;
            }
            result.value.runtimeContexts_.push_back(RuntimePluginContext{
                NormalizePluginName(plugin.name),
                plugin.style,
                nextIndex++,
            });
        }
        result.value.outOfRangeReferences_ =
            std::make_shared<std::vector<std::atomic<std::uint64_t>>>(
                result.value.contexts_.size());
        result.value.snapshotDescriptor_ = BuildSnapshotDescriptor(
            result.value.contexts_,
            result.value.runtimeContexts_);
        return result;
    }

    LoadOrderResult<FormKey> FormIdResolver::ResolveRecord(
        std::size_t sourcePluginIndex,
        std::uint32_t rawFormId) const
    {
        LoadOrderResult<FormKey> result{};
        if (sourcePluginIndex >= contexts_.size()) {
            result.error = "source plugin index lies outside the load order";
            return result;
        }
        result.value = ResolveWithContext(contexts_[sourcePluginIndex], rawFormId);
        return result;
    }

    LoadOrderResult<std::optional<FormKey>> FormIdResolver::ResolveReference(
        std::size_t sourcePluginIndex,
        std::uint32_t rawFormId,
        OutOfRangeMasterPolicy policy) const
    {
        LoadOrderResult<std::optional<FormKey>> result{};
        if (sourcePluginIndex >= contexts_.size()) {
            result.error = "source plugin index lies outside the load order";
            return result;
        }
        if (rawFormId == 0) {
            return result;
        }
        const auto& context = contexts_[sourcePluginIndex];
        const auto index = (rawFormId & 0xFF000000u) >> 24u;
        if (index >= context.full.size()) {
            if (policy == OutOfRangeMasterPolicy::reject || index >= 0xFEu) {
                result.error =
                    "payload FormID master index lies outside source context";
                return result;
            }
            if (outOfRangeReferences_ &&
                sourcePluginIndex < outOfRangeReferences_->size()) {
                (*outOfRangeReferences_)[sourcePluginIndex].fetch_add(
                    1, std::memory_order_relaxed);
            }
            result.value = FormKey{ context.current, rawFormId & 0x00FFFFFFu };
            return result;
        }
        result.value = FormKey{ context.full[index], rawFormId & 0x00FFFFFFu };
        return result;
    }

    std::uint64_t FormIdResolver::OutOfRangeReferences(
        std::size_t sourcePluginIndex) const noexcept
    {
        if (!outOfRangeReferences_ ||
            sourcePluginIndex >= outOfRangeReferences_->size()) {
            return 0;
        }
        return (*outOfRangeReferences_)[sourcePluginIndex].load(
            std::memory_order_relaxed);
    }

    LoadOrderResult<std::uint32_t> FormIdResolver::EncodeRuntimeFormId(
        const FormKey& key) const
    {
        LoadOrderResult<std::uint32_t> result{};
        const auto normalized = NormalizePluginName(key.plugin);
        const auto found = std::ranges::find_if(
            runtimeContexts_,
            [&](const RuntimePluginContext& context) {
                return context.name == normalized;
            });
        if (found == runtimeContexts_.end()) {
            result.error = "FormKey origin plugin is absent from the load order";
            return result;
        }
        if (found->style == PluginStyle::small) {
            if (key.localId > 0xFFFu) {
                result.error = "small-plugin FormKey local ID exceeds 12 bits";
                return result;
            }
            result.value = kSmallFormMarker |
                (found->index << 12u) | key.localId;
            return result;
        }
        if (key.localId > 0xFFFFFFu) {
            result.error = "full-plugin FormKey local ID exceeds 24 bits";
            return result;
        }
        result.value = (found->index << 24u) | key.localId;
        return result;
    }

    std::optional<FormIdResolver::RuntimePluginContext> FormIdResolver::RuntimePlugin(
        std::string_view name) const
    {
        const auto normalized = NormalizePluginName(name);
        for (const auto& context : runtimeContexts_) {
            if (context.name == normalized) {
                return context;
            }
        }
        return std::nullopt;
    }

    std::size_t FormIdResolver::PluginCount() const noexcept
    {
        return contexts_.size();
    }

    std::string_view FormIdResolver::SnapshotDescriptor() const noexcept
    {
        return snapshotDescriptor_;
    }

    LoadOrderResult<PluginHeader> DecodePluginHeader(
        std::span<const std::byte> plugin,
        const PluginIndex& index,
        std::string name)
    {
        LoadOrderResult<PluginHeader> result{};
        result.value.name = std::move(name);
        if (result.value.name.empty()) {
            result.error = "plugin name is empty";
            return result;
        }
        if (index.records.empty() || index.records.front().type != kTes4) {
            result.error = "plugin does not begin with a TES4 record";
            return result;
        }

        const auto& headerRecord = index.records.front();
        result.value.style = (headerRecord.flags & kSmallMasterFlag) != 0 ?
            PluginStyle::small : PluginStyle::full;
        const auto payload = ReadRecordPayload(plugin, headerRecord);
        if (!payload) {
            result.error = payload.error;
            return result;
        }
        const auto subrecords = ScanSubrecords(payload.bytes);
        if (!subrecords) {
            result.error = subrecords.error;
            return result;
        }
        for (const auto& subrecord : subrecords.subrecords) {
            if (subrecord.type != kMaster) {
                continue;
            }
            const auto master = ReadPluginName(std::span(payload.bytes).subspan(
                subrecord.dataOffset,
                subrecord.dataSize));
            if (master.empty()) {
                result.error = "TES4 MAST contains an empty plugin name";
                return result;
            }
            result.value.masters.push_back(master);
        }
        return result;
    }

    LoadOrderResult<FormKey> ResolveRecordFormKey(
        const PluginHeader& plugin,
        std::span<const PluginHeader> knownPlugins,
        std::uint32_t rawFormId)
    {
        const auto resolver = FormIdResolver::Create(knownPlugins);
        if (!resolver) {
            return LoadOrderResult<FormKey>{ {}, resolver.error };
        }
        const auto normalizedName = NormalizePluginName(plugin.name);
        for (std::size_t index = 0; index < knownPlugins.size(); ++index) {
            if (NormalizePluginName(knownPlugins[index].name) == normalizedName) {
                return resolver.value.ResolveRecord(index, rawFormId);
            }
        }
        return LoadOrderResult<FormKey>{ {}, "source plugin is absent from the load order" };
    }

    LoadOrderResult<std::vector<ResolvedRecord>> ResolveWinningRecords(
        std::span<const PluginHeader> plugins,
        std::span<const PluginIndex> indexes)
    {
        LoadOrderResult<std::vector<ResolvedRecord>> result{};
        if (plugins.size() != indexes.size()) {
            result.error = "plugin header and index counts differ";
            return result;
        }

        const auto resolver = FormIdResolver::Create(plugins);
        if (!resolver) {
            result.error = resolver.error;
            return result;
        }

        std::unordered_map<FormKey, std::size_t, FormKeyHash> winnerPositions;
        std::size_t estimatedRecords = 0;
        for (const auto& index : indexes) {
            estimatedRecords += index.records.size();
        }
        winnerPositions.reserve(estimatedRecords);
        result.value.reserve(estimatedRecords);
        for (std::size_t pluginIndex = 0; pluginIndex < plugins.size(); ++pluginIndex) {
            const auto& records = indexes[pluginIndex].records;
            for (std::size_t recordIndex = 0; recordIndex < records.size(); ++recordIndex) {
                const auto& record = records[recordIndex];
                if (record.type == kTes4) {
                    continue;
                }
                if (record.type == kToft) {
                    result.error = plugins[pluginIndex].name +
                        ": unsupported TOFT stream-control record at index " +
                        std::to_string(recordIndex);
                    return result;
                }
                // Native SeekNextForm(skipIgnored=true) skips ordinary ignored
                // records before dispatch. Keep the scanner's raw records
                // intact, but do not admit them as overrides.
                if ((record.flags & kIgnoredRecordFlag) != 0u) {
                    continue;
                }
                auto key = resolver.value.ResolveRecord(pluginIndex, record.formId);
                if (!key) {
                    result.error = plugins[pluginIndex].name + ": " + key.error;
                    return result;
                }
                const auto found = winnerPositions.find(key.value);
                if (found == winnerPositions.end()) {
                    const auto position = result.value.size();
                    winnerPositions.emplace(key.value, position);
                    result.value.push_back(ResolvedRecord{
                        std::move(key.value),
                        pluginIndex,
                        recordIndex,
                        (record.flags & kDeletedRecordFlag) != 0 });
                } else {
                    result.value[found->second] = ResolvedRecord{
                        std::move(key.value),
                        pluginIndex,
                        recordIndex,
                        (record.flags & kDeletedRecordFlag) != 0 };
                }
            }
        }
        return result;
    }
}
