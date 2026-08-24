#include "ogc/LargeReferenceRuntimeCapture.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <limits>
#include <new>
#include <sstream>
#include <string_view>
#include <utility>

namespace ogc
{
    namespace
    {
        [[nodiscard]] bool IsHash(std::string_view value) noexcept
        {
            if (value.size() != 64u) {
                return false;
            }
            return std::all_of(
                value.begin(),
                value.end(),
                [](char character) {
                    return std::isdigit(static_cast<unsigned char>(character)) != 0 ||
                        (character >= 'a' && character <= 'f');
                });
        }

        [[nodiscard]] bool IsAllowedCase(std::string_view value) noexcept
        {
            return value == "stock-solitude" ||
                value == "fixture-order-a" ||
                value == "fixture-order-b";
        }

        void AppendJsonString(std::string& output, std::string_view value)
        {
            output.push_back('"');
            for (const auto character : value) {
                switch (character) {
                case '"':
                    output.append("\\\"");
                    break;
                case '\\':
                    output.append("\\\\");
                    break;
                case '\n':
                    output.append("\\n");
                    break;
                case '\r':
                    output.append("\\r");
                    break;
                case '\t':
                    output.append("\\t");
                    break;
                default:
                    if (static_cast<unsigned char>(character) < 0x20u) {
                        output.push_back('?');
                    } else {
                        output.push_back(character);
                    }
                    break;
                }
            }
            output.push_back('"');
        }

        void AppendCell(
            std::string& output,
            const RuntimeLargeReferenceCell& cell)
        {
            output.push_back('[');
            output.append(std::to_string(cell.x));
            output.push_back(',');
            output.append(std::to_string(cell.y));
            output.push_back(']');
        }

        void AppendFormIds(
            std::string& output,
            const std::vector<std::uint32_t>& formIds)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < formIds.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                output.append(std::to_string(formIds[index]));
            }
            output.push_back(']');
        }

        void AppendFullBucket(
            std::string& output,
            const RuntimeFullMapBucket& bucket)
        {
            output.append("{\"cell\":");
            AppendCell(output, bucket.cell);
            output.append(",\"form_ids\":");
            AppendFormIds(output, bucket.formIds);
            output.append(",\"iteration\":");
            output.append(std::to_string(bucket.iteration));
            output.push_back('}');
        }

        void AppendFilteredBucket(
            std::string& output,
            const RuntimeFilteredMapBucket& bucket)
        {
            output.append("{\"cell\":");
            AppendCell(output, bucket.cell);
            output.append(",\"form_ids\":");
            AppendFormIds(output, bucket.formIds);
            output.append(",\"iteration\":");
            output.append(std::to_string(bucket.iteration));
            output.push_back('}');
        }

        void AppendReverseEntry(
            std::string& output,
            const RuntimeReverseMapEntry& entry)
        {
            output.append("{\"form_id\":");
            output.append(std::to_string(entry.formId));
            output.append(",\"containing_cell\":");
            AppendCell(output, entry.containingCell);
            output.append(",\"iteration\":");
            output.append(std::to_string(entry.iteration));
            output.push_back('}');
        }

        template <class Bucket>
        [[nodiscard]] bool HasDuplicateCells(
            const std::vector<Bucket>& buckets)
        {
            std::vector<RuntimeLargeReferenceCell> cells;
            cells.reserve(buckets.size());
            for (const auto& bucket : buckets) {
                cells.push_back(bucket.cell);
            }
            std::sort(cells.begin(), cells.end());
            return std::adjacent_find(cells.begin(), cells.end()) != cells.end();
        }

        template <class Bucket>
        [[nodiscard]] bool HasNonContiguousIteration(
            const std::vector<Bucket>& buckets) noexcept
        {
            for (std::size_t index = 0u; index < buckets.size(); ++index) {
                if (buckets[index].iteration != index) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] bool HasDuplicateFormIds(
            const std::vector<RuntimeReverseMapEntry>& entries)
        {
            std::vector<std::uint32_t> formIds;
            formIds.reserve(entries.size());
            for (const auto& entry : entries) {
                formIds.push_back(entry.formId);
            }
            std::sort(formIds.begin(), formIds.end());
            return std::adjacent_find(formIds.begin(), formIds.end()) != formIds.end();
        }

        template <class Bucket>
        [[nodiscard]] std::size_t FormIdCount(
            const std::vector<Bucket>& buckets) noexcept
        {
            std::size_t count = 0u;
            for (const auto& bucket : buckets) {
                if (bucket.formIds.size() >
                    std::numeric_limits<std::size_t>::max() - count) {
                    return std::numeric_limits<std::size_t>::max();
                }
                count += bucket.formIds.size();
            }
            return count;
        }

        template <class Bucket>
        [[nodiscard]] bool HasUnreadable(
            const std::vector<Bucket>& buckets) noexcept
        {
            return std::any_of(
                buckets.begin(),
                buckets.end(),
                [](const auto& bucket) { return !bucket.readable; });
        }

        [[nodiscard]] RuntimeLargeReferenceCaptureResult Failure(
            RuntimeLargeReferenceCaptureStatus status,
            std::size_t itemIndex,
            std::string error)
        {
            RuntimeLargeReferenceCaptureResult result;
            result.status = status;
            result.itemIndex = itemIndex;
            result.error = std::move(error);
            return result;
        }

        template <class Bucket>
        void SortCanonical(std::vector<Bucket>& buckets)
        {
            std::sort(
                buckets.begin(),
                buckets.end(),
                [](const auto& left, const auto& right) {
                    if (left.cell != right.cell) {
                        return left.cell < right.cell;
                    }
                    return left.formIds < right.formIds;
                });
        }

        [[nodiscard]] std::string BuildJson(
            const RuntimeLargeReferenceCaptureInput& input,
            std::vector<RuntimeFullMapBucket> fullCanonical,
            std::vector<RuntimeReverseMapEntry> reverseCanonical,
            std::vector<RuntimeFilteredMapBucket> filteredCanonical)
        {
            std::string output;
            output.reserve(4096u);
            output.append("{\"schema\":");
            output.append(std::to_string(kLargeReferenceRuntimeSchema));
            output.append(",\"event\":\"large-ref-merge-capture\",\"status\":\"ready\",\"runtime\":");
            AppendJsonString(output, input.runtime);
            output.append(",\"phase\":");
            AppendJsonString(output, kLargeReferenceCapturePhase);
            output.append(",\"executable_sha256\":");
            AppendJsonString(output, input.executableSha256);
            output.append(",\"address_library_sha256\":");
            AppendJsonString(output, input.addressLibrarySha256);
            output.append(",\"plugin_sha256\":");
            AppendJsonString(output, input.pluginSha256);
            output.append(",\"case_id\":");
            AppendJsonString(output, input.caseId);
            output.append(",\"worldspace_form_id\":");
            char worldspaceBuffer[9]{};
            std::snprintf(
                worldspaceBuffer,
                sizeof(worldspaceBuffer),
                "%08X",
                input.worldspaceFormId);
            AppendJsonString(output, worldspaceBuffer);
            output.append(",\"maps\":{\"full\":{\"iteration\":[");
            for (std::size_t index = 0u; index < input.maps.full.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                AppendFullBucket(output, input.maps.full[index]);
            }
            output.append("],\"canonical\":[");
            for (std::size_t index = 0u; index < fullCanonical.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                AppendFullBucket(output, fullCanonical[index]);
            }
            output.append("]},\"reverse\":{\"iteration\":[");
            for (std::size_t index = 0u;
                 index < input.maps.reverse.size();
                 ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                AppendReverseEntry(output, input.maps.reverse[index]);
            }
            output.append("],\"canonical\":[");
            for (std::size_t index = 0u;
                 index < reverseCanonical.size();
                 ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                AppendReverseEntry(output, reverseCanonical[index]);
            }
            output.append("]},\"filtered\":{\"iteration\":[");
            for (std::size_t index = 0u;
                 index < input.maps.filtered.size();
                 ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                AppendFilteredBucket(output, input.maps.filtered[index]);
            }
            output.append("],\"canonical\":[");
            for (std::size_t index = 0u;
                 index < filteredCanonical.size();
                 ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                AppendFilteredBucket(output, filteredCanonical[index]);
            }
            output.append("]}}}");
            return output;
        }
    }

    RuntimeLargeReferenceCaptureResult
        SerializeLargeReferenceRuntimeCapture(
            const RuntimeLargeReferenceCaptureInput& input,
            std::string_view expectedRuntime,
            std::uint32_t expectedWorldspace,
            const RuntimeLargeReferenceCaptureLimits& limits)
    {
        try {
            if (input.runtime != expectedRuntime ||
                input.worldspaceFormId != expectedWorldspace ||
                !IsHash(input.executableSha256) ||
                !IsHash(input.addressLibrarySha256) ||
                !IsHash(input.pluginSha256) ||
                !IsAllowedCase(input.caseId)) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::identityMismatch,
                    0u,
                    "runtime, worldspace, or input hash identity mismatch");
            }
            if (input.maps.full.size() > limits.maximumFullBuckets ||
                input.maps.reverse.size() > limits.maximumReverseEntries ||
                input.maps.filtered.size() > limits.maximumFilteredBuckets) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::resourceLimit,
                    0u,
                    "runtime map bucket count exceeds configured cap");
            }
            const auto fullFormIds = FormIdCount(input.maps.full);
            const auto filteredFormIds = FormIdCount(input.maps.filtered);
            const auto totalFormIdsOverflow =
                fullFormIds == std::numeric_limits<std::size_t>::max() ||
                filteredFormIds == std::numeric_limits<std::size_t>::max() ||
                fullFormIds > std::numeric_limits<std::size_t>::max() - filteredFormIds;
            const auto totalFormIds = totalFormIdsOverflow
                ? std::numeric_limits<std::size_t>::max()
                : fullFormIds + filteredFormIds;
            if (totalFormIdsOverflow ||
                totalFormIds > limits.maximumFormIds ||
                input.maps.reverse.size() > limits.maximumFormIds - totalFormIds) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::resourceLimit,
                    0u,
                    "runtime map FormID count exceeds configured cap");
            }
            if (HasUnreadable(input.maps.full) ||
                HasUnreadable(input.maps.reverse) ||
                HasUnreadable(input.maps.filtered)) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::unreadable,
                    0u,
                    "runtime map contains an unreadable entry");
            }
            if (HasNonContiguousIteration(input.maps.full) ||
                HasNonContiguousIteration(input.maps.reverse) ||
                HasNonContiguousIteration(input.maps.filtered)) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::malformed,
                    0u,
                    "runtime map iteration is not contiguous");
            }
            if (HasDuplicateCells(input.maps.full) ||
                HasDuplicateFormIds(input.maps.reverse) ||
                HasDuplicateCells(input.maps.filtered)) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::malformed,
                    0u,
                    "runtime map contains an impossible duplicate key");
            }

            auto fullCanonical = input.maps.full;
            auto reverseCanonical = input.maps.reverse;
            auto filteredCanonical = input.maps.filtered;
            SortCanonical(fullCanonical);
            std::sort(
                reverseCanonical.begin(),
                reverseCanonical.end(),
                [](const auto& left, const auto& right) {
                    return left.formId < right.formId;
                });
            SortCanonical(filteredCanonical);
            const auto json = BuildJson(
                input,
                std::move(fullCanonical),
                std::move(reverseCanonical),
                std::move(filteredCanonical));
            if (json.size() > limits.maximumJsonBytes) {
                return Failure(
                    RuntimeLargeReferenceCaptureStatus::resourceLimit,
                    0u,
                    "runtime capture JSON exceeds configured cap");
            }
            RuntimeLargeReferenceCaptureResult result;
            result.status = RuntimeLargeReferenceCaptureStatus::ready;
            result.json = json;
            return result;
        } catch (const std::bad_alloc&) {
            return Failure(
                RuntimeLargeReferenceCaptureStatus::allocationFailure,
                0u,
                "runtime capture allocation failed");
        } catch (const std::length_error&) {
            return Failure(
                RuntimeLargeReferenceCaptureStatus::allocationFailure,
                0u,
                "runtime capture length failed");
        }
    }
}
