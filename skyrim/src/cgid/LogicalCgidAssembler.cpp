#include "ogc/cgid/LogicalCgidAssembler.h"

#include "ogc/grass/GrassPlacement.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ogc
{
    namespace
    {
        using Key = std::pair<std::string, std::uint32_t>;

        struct TypeState
        {
            FormKey key;
            std::size_t fileTypeIndex{};
            std::uint32_t groupCapacity{};
            std::vector<std::uint16_t> quadrantWords;
        };

        [[nodiscard]] Key MakeKey(const FormKey& key)
        {
            return { key.plugin, key.localId };
        }

        [[nodiscard]] LogicalCgidAssemblyResult Failure(
            LogicalCgidAssemblyResult result,
            LogicalCgidAssemblyStatus status,
            std::string error,
            std::size_t batchIndex = 0)
        {
            result.status = status;
            result.error = std::move(error);
            result.parameterBatchIndex = batchIndex;
            return result;
        }
    }

    LogicalCgidAssemblyResult AssembleNgioLogicalCgid(
        const BaseLandCompileResult& placement,
        std::span<const GrassGeometryMetadata> geometry,
        const std::array<std::int32_t, 2>& cellCoordinates,
        CgidTriangleTotalPolicy triangleTotalPolicy,
        CgidTypeDuplicationPolicy duplicationPolicy)
    {
        LogicalCgidAssemblyResult result;
        if (!placement) {
            return Failure(
                std::move(result),
                LogicalCgidAssemblyStatus::invalidPlacement,
                "logical CGID assembly requires ready base-LAND placement");
        }

        std::map<Key, const BaseLandEncounteredGrass*> encountered;
        for (const auto& grass : placement.encounteredGrasses) {
            if (!encountered.emplace(MakeKey(grass.key), &grass).second) {
                return Failure(
                    std::move(result),
                    LogicalCgidAssemblyStatus::invalidInput,
                    "logical placement contains duplicate encountered GRAS keys");
            }
        }
        std::map<Key, const GrassGeometryMetadata*> geometries;
        for (const auto& metadata : geometry) {
            if (!geometries.emplace(MakeKey(metadata.grass), &metadata).second) {
                return Failure(
                    std::move(result),
                    LogicalCgidAssemblyStatus::invalidInput,
                    "logical CGID geometry contains duplicate GRAS keys");
            }
        }

        const auto blockOrigin = ComputeGrassBlockOrigin(cellCoordinates);
        if (triangleTotalPolicy !=
            CgidTriangleTotalPolicy::canonicalZero) {
            return Failure(
                std::move(result),
                LogicalCgidAssemblyStatus::invalidInput,
                "logical CGID triangle-total policy is unsupported");
        }
        constexpr std::uint32_t sourceGeometryAux = 0u;
        std::vector<TypeState> states;
        std::map<Key, std::vector<std::size_t>> statesByGrass;
        std::uint8_t activeQuadrant = 0;

        const auto flush = [&]() -> std::string {
            for (auto& state : states) {
                const auto patches = BuildCgidPatchesForFlushedBatch(
                    state.quadrantWords,
                    kGrassInstanceHalfwordStride,
                    state.groupCapacity,
                    blockOrigin,
                    sourceGeometryAux);
                if (!patches) {
                    return patches.error;
                }
                auto& destination =
                    result.file.grassTypes[state.fileTypeIndex].patches;
                destination.insert(
                    destination.end(),
                    std::make_move_iterator(patches.value.begin()),
                    std::make_move_iterator(patches.value.end()));
                state.quadrantWords.clear();
            }
            return {};
        };

        for (std::size_t batchIndex = 0;
             batchIndex < placement.parameterBatches.size();
             ++batchIndex) {
            const auto& batch = placement.parameterBatches[batchIndex];
            if (batch.quadrant >= kLandscapeQuadrantCount ||
                batch.quadrant < activeQuadrant ||
                batch.packedWords.size() % kGrassInstanceHalfwordStride != 0) {
                return Failure(
                    std::move(result),
                    LogicalCgidAssemblyStatus::invalidInput,
                    "logical parameter batches have invalid order or stride",
                    batchIndex);
            }
            while (activeQuadrant < batch.quadrant) {
                const auto error = flush();
                if (!error.empty()) {
                    return Failure(
                        std::move(result),
                        LogicalCgidAssemblyStatus::patchConstructionFailed,
                        error,
                        batchIndex);
                }
                ++activeQuadrant;
            }

            const auto key = MakeKey(batch.grass);
            const auto grass = encountered.find(key);
            if (grass == encountered.end()) {
                return Failure(
                    std::move(result),
                    LogicalCgidAssemblyStatus::invalidInput,
                    "logical parameter batch has no encountered GRAS metadata",
                    batchIndex);
            }
            const auto metadata = geometries.find(key);
            if (metadata == geometries.end()) {
                return Failure(
                    std::move(result),
                    LogicalCgidAssemblyStatus::missingGeometry,
                    "logical CGID assembly has no resolved mesh metadata",
                    batchIndex);
            }

            std::optional<std::size_t> selectedState;
            auto& matchingStates = statesByGrass[key];
            for (const auto stateIndex : matchingStates) {
                const auto stagedBytes =
                    states[stateIndex].quadrantWords.size() *
                    sizeof(std::uint16_t);
                if (duplicationPolicy ==
                        CgidTypeDuplicationPolicy::stockEngine ||
                    stagedBytes < kNgioDuplicateTypeThresholdBytes) {
                    selectedState = stateIndex;
                    break;
                }
            }
            if (!selectedState) {
                const auto capacity = ComputeCgidGroupCapacity(
                    metadata->second->triangleCount,
                    metadata->second->vertexCount);
                if (!capacity) {
                    return Failure(
                        std::move(result),
                        LogicalCgidAssemblyStatus::invalidGeometry,
                        capacity.error,
                        batchIndex);
                }
                const auto fileTypeIndex = result.file.grassTypes.size();
                result.file.grassTypes.push_back(BuildCgidGrassType(
                    grass->second->definition,
                    grass->second->runtimeFormId));
                states.push_back(TypeState{
                    batch.grass,
                    fileTypeIndex,
                    capacity.value,
                    {},
                });
                selectedState = states.size() - 1u;
                matchingStates.push_back(*selectedState);
                if (matchingStates.size() > 1u) {
                    ++result.counters.duplicateGrassTypes;
                }
            }

            auto& state = states[*selectedState];
            const auto currentInstances =
                state.quadrantWords.size() /
                kGrassInstanceHalfwordStride;
            const auto newInstances =
                batch.packedWords.size() /
                kGrassInstanceHalfwordStride;
            if (!CanAppendGrassQuadrantInstances(
                    currentInstances,
                    newInstances)) {
                if (duplicationPolicy ==
                    CgidTypeDuplicationPolicy::stockEngine) {
                    // Native AddInstances drops the whole append.
                    ++result.counters.skippedAppendBatches;
                    result.counters.skippedAppendInstances += newInstances;
                    continue;
                }
                return Failure(
                    std::move(result),
                    LogicalCgidAssemblyStatus::parameterBatchTooLarge,
                    "NGIO-selected type cannot append the complete parameter batch",
                    batchIndex);
            }
            state.quadrantWords.insert(
                state.quadrantWords.end(),
                batch.packedWords.begin(),
                batch.packedWords.end());
        }

        const auto flushError = flush();
        if (!flushError.empty()) {
            return Failure(
                std::move(result),
                LogicalCgidAssemblyStatus::patchConstructionFailed,
                flushError,
                placement.parameterBatches.size());
        }

        const auto measured = MeasureCgid(result.file);
        if (!measured) {
            return Failure(
                std::move(result),
                LogicalCgidAssemblyStatus::patchConstructionFailed,
                measured.error,
                placement.parameterBatches.size());
        }
        result.counters.grassTypes = result.file.grassTypes.size();
        result.counters.measuredBytes = measured.value;
        for (const auto& type : result.file.grassTypes) {
            result.counters.patches += type.patches.size();
            for (const auto& patch : type.patches) {
                result.counters.instances += patch.InstanceCount();
            }
        }
        result.status = LogicalCgidAssemblyStatus::ready;
        return result;
    }

    std::string_view CgidTypeDuplicationPolicyText(
        CgidTypeDuplicationPolicy policy) noexcept
    {
        switch (policy) {
        case CgidTypeDuplicationPolicy::stockEngine:
            return "stock-engine";
        case CgidTypeDuplicationPolicy::ngioExtendGrassCount:
            return "ngio-extend-grass-count";
        }
        return "unknown";
    }
}
