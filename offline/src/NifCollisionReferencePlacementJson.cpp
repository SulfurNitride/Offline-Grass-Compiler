#include "ogc/NifCollisionReferencePlacementJson.h"

#include "ogc/Json.h"

#include <bit>
#include <charconv>
#include <new>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace ogc
{
    namespace
    {
        class Buffer
        {
        public:
            explicit Buffer(std::size_t maximum) : maximum_(maximum) {}

            [[nodiscard]] bool Append(std::string_view value) noexcept
            {
                if (value.size() > maximum_ -
                        (bytes_.size() <= maximum_ ? bytes_.size() : maximum_)) {
                    failed_ = true;
                    return false;
                }
                try {
                    bytes_.append(value.data(), value.size());
                    return true;
                } catch (const std::bad_alloc&) {
                    failed_ = true;
                    return false;
                } catch (const std::length_error&) {
                    failed_ = true;
                    return false;
                }
            }

            [[nodiscard]] bool AppendChar(char value) noexcept
            {
                return Append(std::string_view(&value, 1u));
            }

            [[nodiscard]] bool AppendUnsigned(std::uint64_t value) noexcept
            {
                char text[32]{};
                const auto conversion = std::to_chars(
                    text, text + sizeof(text), value);
                if (conversion.ec != std::errc{}) {
                    failed_ = true;
                    return false;
                }
                return Append(std::string_view(
                    text,
                    static_cast<std::size_t>(conversion.ptr - text)));
            }

            [[nodiscard]] bool AppendSigned(std::int32_t value) noexcept
            {
                char text[32]{};
                const auto conversion = std::to_chars(
                    text, text + sizeof(text), value);
                if (conversion.ec != std::errc{}) {
                    failed_ = true;
                    return false;
                }
                return Append(std::string_view(
                    text,
                    static_cast<std::size_t>(conversion.ptr - text)));
            }

            [[nodiscard]] bool AppendJsonString(std::string_view value) noexcept
            {
                try {
                    const auto escaped = EscapeJsonString(value);
                    return Append(escaped);
                } catch (const std::bad_alloc&) {
                    failed_ = true;
                    return false;
                } catch (const std::length_error&) {
                    failed_ = true;
                    return false;
                }
            }

            [[nodiscard]] bool Failed() const noexcept { return failed_; }
            [[nodiscard]] std::string Take() noexcept { return std::move(bytes_); }

        private:
            std::size_t maximum_{};
            std::string bytes_;
            bool failed_{};
        };

        [[nodiscard]] std::string_view MembershipName(
            CollisionAuthoringMembershipStatus status) noexcept
        {
            using Status = CollisionAuthoringMembershipStatus;
            switch (status) {
            case Status::directCellCandidate: return "direct-cell-candidate";
            case Status::blockedCell: return "blocked-cell";
            case Status::unsupportedActorCollision: return "unsupported-actor-collision";
            case Status::persistentAttachmentUnknown: return "persistent-attachment-unknown";
            case Status::visibleDistantAttachmentUnknown: return "visible-distant-attachment-unknown";
            case Status::unsupportedGroup: return "unsupported-group";
            }
            return "unknown";
        }

        [[nodiscard]] std::string_view PlacementStatusName(
            NifCollisionReferencePlacementStatus status) noexcept
        {
            using Status = NifCollisionReferencePlacementStatus;
            switch (status) {
            case Status::normalizedReferenceSpaceReady: return "normalized-reference-space-ready";
            case Status::notAttempted: return "not-attempted";
            case Status::unsupportedMembership: return "unsupported-membership";
            case Status::physicalBlocked: return "physical-blocked";
            case Status::assetUnavailable: return "asset-unavailable";
            case Status::ownerUnavailable: return "owner-unavailable";
            case Status::invalidInput: return "invalid-input";
            case Status::nonFiniteInput: return "non-finite-input";
            case Status::unsupportedRotationDomain: return "unsupported-rotation-domain";
            case Status::zeroScale: return "zero-scale";
            case Status::arithmeticOverflow: return "arithmetic-overflow";
            case Status::nonFiniteOutput: return "non-finite-output";
            case Status::floatRangeOverflow: return "float-range-overflow";
            case Status::degenerateAfterFloatConversion: return "degenerate-after-float-conversion";
            case Status::resourceLimit: return "resource-limit";
            case Status::allocationFailure: return "allocation-failure";
            }
            return "unknown";
        }

        [[nodiscard]] std::string_view OwnerStatusName(
            NifCollisionOwnerAttachmentStatus status) noexcept
        {
            using Status = NifCollisionOwnerAttachmentStatus;
            switch (status) {
            case Status::normalizedOwnerSpaceReady: return "normalized-owner-space-ready";
            case Status::localGeometryUnavailable: return "local-geometry-unavailable";
            case Status::invalidInput: return "invalid-input";
            case Status::catalogUnavailable: return "catalog-unavailable";
            case Status::zeroCollisionOwners: return "zero-collision-owners";
            case Status::multipleCollisionOwners: return "multiple-collision-owners";
            case Status::ownerNotReady: return "owner-not-ready";
            case Status::ownerMismatch: return "owner-mismatch";
            case Status::malformedPath: return "malformed-path";
            case Status::emptyGeometry: return "empty-geometry";
            case Status::nonFiniteInput: return "non-finite-input";
            case Status::nonFiniteOutput: return "non-finite-output";
            case Status::floatRangeOverflow: return "float-range-overflow";
            case Status::degenerateAfterFloatConversion: return "degenerate-after-float-conversion";
            case Status::arithmeticOverflow: return "arithmetic-overflow";
            case Status::resourceLimit: return "resource-limit";
            case Status::allocationFailure: return "allocation-failure";
            }
            return "unknown";
        }

        [[nodiscard]] bool AppendHex32(Buffer& output, std::uint32_t value) noexcept
        {
            static constexpr char digits[] = "0123456789abcdef";
            char text[12] = {
                '"', '0', 'x', 0, 0, 0, 0, 0, 0, 0, 0, '"' };
            for (std::size_t index = 0u; index < 8u; ++index) {
                const auto shift = static_cast<unsigned>((7u - index) * 4u);
                text[3u + index] = digits[(value >> shift) & 0xFu];
            }
            return output.Append(std::string_view(text, sizeof(text)));
        }

        [[nodiscard]] bool AppendSha256(
            Buffer& output,
            const std::array<std::uint8_t, 32>& digest) noexcept
        {
            static constexpr char digits[] = "0123456789abcdef";
            char text[66]{};
            text[0] = '"';
            for (std::size_t index = 0u; index < digest.size(); ++index) {
                text[1u + index * 2u] = digits[digest[index] >> 4u];
                text[2u + index * 2u] = digits[digest[index] & 0x0Fu];
            }
            text[65] = '"';
            return output.Append(std::string_view(text, sizeof(text)));
        }

        [[nodiscard]] bool AppendId(Buffer& output, std::optional<WinningRecordId> value)
            noexcept
        {
            return value ? output.AppendUnsigned(value->value) : output.Append("null");
        }

        [[nodiscard]] bool AppendCoordinates(
            Buffer& output,
            const std::optional<std::array<std::int32_t, 2>>& coordinates) noexcept
        {
            if (!coordinates) return output.Append("null");
            return output.Append("[") && output.AppendSigned((*coordinates)[0]) &&
                output.Append(",") && output.AppendSigned((*coordinates)[1]) &&
                output.Append("]");
        }

        [[nodiscard]] bool AppendAabb(
            Buffer& output,
            const std::optional<CollisionAabb>& bounds) noexcept
        {
            if (!bounds) return output.Append("null");
            return output.Append("{\"minimum\":[") &&
                AppendHex32(output, std::bit_cast<std::uint32_t>(bounds->minimum[0])) &&
                output.Append(",") &&
                AppendHex32(output, std::bit_cast<std::uint32_t>(bounds->minimum[1])) &&
                output.Append(",") &&
                AppendHex32(output, std::bit_cast<std::uint32_t>(bounds->minimum[2])) &&
                output.Append("],\"maximum\":[") &&
                AppendHex32(output, std::bit_cast<std::uint32_t>(bounds->maximum[0])) &&
                output.Append(",") &&
                AppendHex32(output, std::bit_cast<std::uint32_t>(bounds->maximum[1])) &&
                output.Append(",") &&
                AppendHex32(output, std::bit_cast<std::uint32_t>(bounds->maximum[2])) &&
                output.Append("]}");
        }
    }

    NifCollisionReferencePlacementJsonResult
    SerializeNifCollisionReferencePlacementJsonl(
        const NifCollisionReferencePlacementIndex& index,
        const NifCollisionReferencePlacementJsonLimits& limits)
    {
        NifCollisionReferencePlacementJsonResult result;
        try {
            if (limits.maximumBytes == 0u ||
                limits.maximumBytes > kMaximumNifCollisionReferencePlacementJsonBytes) {
                result.status = NifCollisionReferencePlacementJsonStatus::resourceLimit;
                result.error = "placement JSON logical-byte limit is invalid";
                return result;
            }
            Buffer output(limits.maximumBytes);
            for (const auto& row : index.Rows()) {
                const bool ready = row.status ==
                    NifCollisionReferencePlacementStatus::normalizedReferenceSpaceReady;
                if ((ready &&
                        (!row.nativeRotationBits || !row.bounds ||
                            !row.geometryDigest ||
                            row.error !=
                                NifCollisionReferencePlacementSummaryError::none)) ||
                    (!ready &&
                        (row.triangleCount != 0u || row.bounds ||
                            row.geometryDigest ||
                            row.error ==
                                NifCollisionReferencePlacementSummaryError::none))) {
                    result.status =
                        NifCollisionReferencePlacementJsonStatus::invalidInput;
                    result.error =
                        "placement summary ready metadata is inconsistent";
                    return result;
                }
                bool ok = output.Append(
                    "{\"event\":\"collision-reference-placement\",\"cell_id\":") &&
                    output.AppendUnsigned(row.cell.value) &&
                    output.Append(",\"worldspace_id\":") &&
                    AppendId(output, row.worldspace) &&
                    output.Append(",\"coordinates\":") &&
                    AppendCoordinates(output, row.coordinates) &&
                    output.Append(",\"cell_flags\":") &&
                    (row.cellFlags ? output.AppendUnsigned(*row.cellFlags) :
                        output.Append("null")) &&
                    output.Append(",\"reference_id\":") &&
                    output.AppendUnsigned(row.reference.value) &&
                    output.Append(",\"base_id\":") &&
                    output.AppendUnsigned(row.base.value) &&
                    output.Append(",\"asset_index\":") &&
                    (row.assetIndex ? output.AppendUnsigned(*row.assetIndex) :
                        output.Append("null")) &&
                    output.Append(",\"membership\":") &&
                    output.AppendJsonString(MembershipName(row.membership)) &&
                    output.Append(",\"raw_physical_blockers\":") &&
                    output.AppendUnsigned(static_cast<std::uint32_t>(row.rawPhysicalBlockers)) &&
                    output.Append(",\"effective_physical_blockers\":") &&
                    output.AppendUnsigned(static_cast<std::uint32_t>(row.effectivePhysicalBlockers)) &&
                    output.Append(",\"owner_semantic_blockers\":") &&
                    output.AppendUnsigned(static_cast<std::uint32_t>(row.ownerSemanticBlockers)) &&
                    output.Append(",\"raw_placement_bits\":[");
                if (!ok) {
                    break;
                }
                for (std::size_t bit = 0u; bit < row.rawPlacementBits.size(); ++bit) {
                    if ((bit != 0u && !output.Append(",")) ||
                        !AppendHex32(output, row.rawPlacementBits[bit])) {
                        ok = false;
                        break;
                    }
                }
                ok = ok && output.Append("],\"convention\":") &&
                    output.AppendJsonString(kNormalizedReferenceSpaceConvention) &&
                    output.Append(",\"native_refr_rotation_bits\":") &&
                    (row.nativeRotationBits ? output.Append("[") : output.Append("null"));
                if (ok && row.nativeRotationBits) {
                    for (std::size_t bit = 0u;
                         bit < row.nativeRotationBits->size(); ++bit) {
                        if ((bit != 0u && !output.Append(",")) ||
                            !AppendHex32(output, (*row.nativeRotationBits)[bit])) {
                            ok = false;
                            break;
                        }
                    }
                    ok = ok && output.Append("]");
                }
                ok = ok && output.Append(",\"rotation_contract\":") &&
                    output.AppendJsonString(kNativeRefrRotationContract) &&
                    output.Append(",\"status\":") &&
                    output.AppendJsonString(PlacementStatusName(row.status)) &&
                    output.Append(",\"owner_status\":") &&
                    output.AppendJsonString(OwnerStatusName(row.ownerStatus)) &&
                    output.Append(",\"triangle_count\":") &&
                    (ready ? output.AppendUnsigned(row.triangleCount) :
                        output.Append("null")) &&
                    output.Append(",\"aabb\":") &&
                    AppendAabb(output, ready ? row.bounds : std::nullopt) &&
                    output.Append(",\"geometry_sha256\":") &&
                    (ready ? AppendSha256(output, *row.geometryDigest) :
                        output.Append("null")) &&
                    output.Append(",\"error\":") &&
                    output.AppendJsonString(
                        NifCollisionReferencePlacementSummaryErrorMessage(
                            row.error)) &&
                    output.Append("}\n");
                if (!ok) {
                    break;
                }
            }
            if (output.Failed()) {
                result.status = NifCollisionReferencePlacementJsonStatus::resourceLimit;
                result.error = "placement JSON exceeds logical-byte limit";
                return result;
            }
            result.status = NifCollisionReferencePlacementJsonStatus::ready;
            result.jsonl = output.Take();
            return result;
        } catch (const std::bad_alloc&) {
            result.status = NifCollisionReferencePlacementJsonStatus::allocationFailure;
            return result;
        } catch (const std::length_error&) {
            result.status = NifCollisionReferencePlacementJsonStatus::allocationFailure;
            return result;
        }
    }
}
