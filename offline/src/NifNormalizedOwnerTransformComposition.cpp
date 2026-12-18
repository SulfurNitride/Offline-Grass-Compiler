#include "ogc/NifNormalizedOwnerTransformComposition.h"

#include <cmath>
#include <limits>

namespace ogc
{
    namespace
    {
        constexpr std::size_t kNoIndex =
            (std::numeric_limits<std::size_t>::max)();

        [[nodiscard]] bool FiniteTransform(
            const NifSceneTransform& transform) noexcept
        {
            if (!std::isfinite(transform.scale) || transform.scale == 0.0F)
                return false;
            for (const auto value : transform.translation) {
                if (!std::isfinite(value)) return false;
            }
            for (const auto value : transform.rotation) {
                if (!std::isfinite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] bool FiniteTransform(
            const NifNormalizedOwnerTransform& transform) noexcept
        {
            if (!std::isfinite(transform.scale)) return false;
            for (const auto value : transform.translation) {
                if (!std::isfinite(value)) return false;
            }
            for (const auto value : transform.rotation) {
                if (!std::isfinite(value)) return false;
            }
            return true;
        }

        [[nodiscard]] NifNormalizedOwnerTransform Compose(
            const NifNormalizedOwnerTransform& parent,
            const NifSceneTransform& local) noexcept
        {
            NifNormalizedOwnerTransform result;
            result.scale = parent.scale * static_cast<double>(local.scale);
            for (std::size_t row = 0u; row < 3u; ++row) {
                double translated = parent.translation[row];
                for (std::size_t axis = 0u; axis < 3u; ++axis) {
                    translated += parent.scale *
                        parent.rotation[row * 3u + axis] *
                        static_cast<double>(local.translation[axis]);
                }
                result.translation[row] = translated;
                for (std::size_t column = 0u; column < 3u; ++column) {
                    double value = 0.0;
                    for (std::size_t axis = 0u; axis < 3u; ++axis) {
                        value += parent.rotation[row * 3u + axis] *
                            static_cast<double>(local.rotation[
                                axis * 3u + column]);
                    }
                    result.rotation[row * 3u + column] = value;
                }
            }
            return result;
        }
    }

    std::string_view NifNormalizedOwnerTransformCompositionStatusName(
        NifNormalizedOwnerTransformCompositionStatus status) noexcept
    {
        using Status = NifNormalizedOwnerTransformCompositionStatus;
        switch (status) {
        case Status::ready: return "ready";
        case Status::emptyPath: return "empty-path";
        case Status::pathLimit: return "path-limit";
        case Status::malformedPath: return "malformed-path";
        case Status::nonFiniteInput: return "non-finite-input";
        case Status::nonFiniteOutput: return "non-finite-output";
        }
        return "unknown";
    }

    NifNormalizedOwnerTransformCompositionResult
        ComposeNifNormalizedOwnerTransform(
            std::span<const NifCollisionOwnerPathElement> rootToOwnerPath,
            std::size_t maximumPathElements)
    {
        NifNormalizedOwnerTransformCompositionResult result;
        if (rootToOwnerPath.empty()) {
            result.status =
                NifNormalizedOwnerTransformCompositionStatus::emptyPath;
            result.error = "owner path is empty";
            return result;
        }
        if (maximumPathElements == 0u ||
            rootToOwnerPath.size() > maximumPathElements) {
            result.status =
                NifNormalizedOwnerTransformCompositionStatus::pathLimit;
            result.error = "owner path exceeds the configured element limit";
            return result;
        }

        for (std::size_t index = 0u; index < rootToOwnerPath.size(); ++index) {
            const auto& element = rootToOwnerPath[index];
            if ((index == 0u && element.parentBlockIndex != kNifNoReference) ||
                (index != 0u && element.parentBlockIndex !=
                    rootToOwnerPath[index - 1u].blockIndex)) {
                result.status =
                    NifNormalizedOwnerTransformCompositionStatus::malformedPath;
                result.failingPathElement = index;
                result.error = index == 0u ?
                    "owner path root has a parent" :
                    "owner path parent relation is not contiguous";
                return result;
            }
            for (std::size_t prior = 0u; prior < index; ++prior) {
                if (rootToOwnerPath[prior].blockIndex == element.blockIndex) {
                    result.status =
                        NifNormalizedOwnerTransformCompositionStatus::malformedPath;
                    result.failingPathElement = index;
                    result.error = "owner path repeats a block";
                    return result;
                }
            }
        }
        for (std::size_t index = 0u; index < rootToOwnerPath.size(); ++index) {
            if (!FiniteTransform(rootToOwnerPath[index].transform)) {
                result.status =
                    NifNormalizedOwnerTransformCompositionStatus::nonFiniteInput;
                result.failingPathElement = index;
                result.error =
                    "owner path contains a non-finite or zero-scale transform";
                return result;
            }
        }

        NifNormalizedOwnerTransform composed;
        // The default rotation in this local accumulator must be exact
        // identity; the public result intentionally uses zero rotation until
        // a successful composition is returned.
        composed.rotation = {
            1.0, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0 };
        for (std::size_t index = 0u; index < rootToOwnerPath.size(); ++index) {
            composed = Compose(composed, rootToOwnerPath[index].transform);
            if (!FiniteTransform(composed)) {
                result.status =
                    NifNormalizedOwnerTransformCompositionStatus::nonFiniteOutput;
                result.failingPathElement = index;
                result.error = "owner transform composition is non-finite";
                return result;
            }
        }
        result.transform = composed;
        result.status = NifNormalizedOwnerTransformCompositionStatus::ready;
        result.failingPathElement = kNoIndex;
        return result;
    }
}
