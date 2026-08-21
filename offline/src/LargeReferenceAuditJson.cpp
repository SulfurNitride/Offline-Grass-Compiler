#include "ogc/LargeReferenceAuditJson.h"

#include <limits>
#include <new>
#include <string>
#include <stdexcept>
#include <utility>

namespace ogc
{
    namespace
    {
        std::string RowJson(const LargeReferenceAuditRow& row)
        {
            return "{\"schema\":1,\"occurrence\":" +
                std::to_string(row.occurrenceIndex) +
                ",\"definition\":" + std::to_string(row.definitionIndex) +
                ",\"block\":" + std::to_string(row.blockIndex) +
                ",\"source_plugin\":" +
                std::to_string(row.sourcePluginIndex) +
                ",\"source_record\":" +
                std::to_string(row.sourceRecordIndex) +
                ",\"source_subrecord\":" +
                std::to_string(row.sourceSubrecordIndex) +
                ",\"source_rnam\":" +
                std::to_string(row.sourceRnamIndex) +
                ",\"source_entry\":" +
                std::to_string(row.sourceEntryIndex) +
                ",\"raw_worldspace\":" +
                std::to_string(row.rawWorldspaceFormId) +
                ",\"raw_reference\":" +
                std::to_string(row.rawReferenceFormId) +
                ",\"worldspace_status\":" +
                std::to_string(static_cast<unsigned>(row.worldspaceStatus)) +
                ",\"reference_status\":" +
                std::to_string(static_cast<unsigned>(row.referenceStatus)) +
                ",\"worldspace_id\":" + std::to_string(row.worldspace.value) +
                ",\"reference_id\":" + std::to_string(row.reference.value) +
                ",\"outer_x\":" + std::to_string(row.outerCell.x) +
                ",\"outer_y\":" + std::to_string(row.outerCell.y) +
                ",\"containing_x\":" +
                std::to_string(row.containingCell.x) +
                ",\"containing_y\":" +
                std::to_string(row.containingCell.y) +
                ",\"occurrence_flags\":" +
                std::to_string(row.occurrenceFlags) +
                ",\"group_index\":" + std::to_string(row.groupIndex.value_or(
                    std::numeric_limits<std::size_t>::max())) +
                ",\"flags\":" + std::to_string(row.flags) +
                ",\"status\":" +
                std::to_string(static_cast<unsigned>(row.status)) +
                ",\"placed_present\":" +
                std::to_string(row.placedEntryPresent ? 1 : 0) +
                ",\"placed_status\":" +
                std::to_string(static_cast<unsigned>(row.placedStatus)) +
                ",\"group\":" + std::to_string(row.childGroupType) +
                ",\"persistent\":" +
                std::to_string(row.persistent ? 1 : 0) +
                ",\"initially_disabled\":" +
                std::to_string(row.initiallyDisabled ? 1 : 0) +
                ",\"xesp\":" + std::to_string(row.hasEnableParent ? 1 : 0) +
                ",\"direct_worldspace_status\":" +
                std::to_string(static_cast<unsigned>(row.directWorldspaceStatus)) +
                ",\"direct_cell_status\":" +
                std::to_string(static_cast<unsigned>(row.directCellStatus)) +
                ",\"direct_worldspace_id\":" +
                std::to_string(row.directWorldspace ?
                    row.directWorldspace->value :
                    std::numeric_limits<std::uint32_t>::max()) +
                ",\"direct_cell_id\":" +
                std::to_string(row.directCell ? row.directCell->value :
                    std::numeric_limits<std::uint32_t>::max()) +
                ",\"physical_status\":" +
                std::to_string(static_cast<unsigned>(row.physicalStatus)) +
                ",\"physical_cell_id\":" +
                std::to_string(row.physicalCell ? row.physicalCell->value :
                    std::numeric_limits<std::uint32_t>::max()) +
                ",\"physical_worldspace_id\":" +
                std::to_string(row.physicalWorldspace ?
                    row.physicalWorldspace->value :
                    std::numeric_limits<std::uint32_t>::max()) +
                ",\"rnam_worldspace_matches_direct\":" +
                std::to_string(row.occurrenceWorldspaceMatchesDirect ? 1 : 0) +
                ",\"rnam_worldspace_matches_physical\":" +
                std::to_string(row.occurrenceWorldspaceMatchesPhysical ? 1 : 0) +
                ",\"direct_worldspace_matches_physical\":" +
                std::to_string(row.directWorldspaceMatchesPhysical ? 1 : 0) +
                ",\"direct_cell_matches_physical\":" +
                std::to_string(row.directCellMatchesPhysical ? 1 : 0) +
                ",\"physical_x\":" + std::to_string(row.physicalCoordinates ?
                    (*row.physicalCoordinates)[0] :
                    std::numeric_limits<std::int32_t>::min()) +
                ",\"physical_y\":" + std::to_string(row.physicalCoordinates ?
                    (*row.physicalCoordinates)[1] :
                    std::numeric_limits<std::int32_t>::min()) +
                ",\"raw_physical_blockers\":" +
                std::to_string(static_cast<unsigned>(row.rawPhysicalBlockers)) +
                ",\"effective_physical_blockers\":" +
                std::to_string(static_cast<unsigned>(row.effectivePhysicalBlockers)) +
                ",\"position_status\":" +
                std::to_string(static_cast<unsigned>(row.positionStatus)) +
                ",\"position_cell_x\":" + std::to_string(row.positionCell ?
                    (*row.positionCell)[0] :
                    std::numeric_limits<std::int32_t>::min()) +
                ",\"position_cell_y\":" + std::to_string(row.positionCell ?
                    (*row.positionCell)[1] :
                    std::numeric_limits<std::int32_t>::min()) +
                "}\n";
        }
    }

    LargeReferenceAuditJsonResult SerializeLargeReferenceAuditJsonl(
        const LargeReferenceAuditIndex& audit,
        const LargeReferenceAuditJsonLimits& limits)
    {
        LargeReferenceAuditJsonResult result;
        std::size_t rowIndex = 0u;
        try {
            if (limits.maximumBytes > kMaximumLargeReferenceAuditJsonBytes) {
                result.status = LargeReferenceAuditJsonStatus::resourceLimit;
                result.error =
                    "large-reference audit JSON byte cap exceeds hard maximum";
                return result;
            }
            // Preflight each complete row and the cumulative byte count before
            // allocating the final document. This makes the caller's bound a
            // transactional logical output cap rather than a post-write check.
            std::size_t totalBytes = 0u;
            for (const auto& row : audit.Rows()) {
                const auto serialized = RowJson(row);
                if (serialized.size() > limits.maximumBytes - totalBytes) {
                    result.status = LargeReferenceAuditJsonStatus::resourceLimit;
                    result.rowIndex = rowIndex;
                    result.error = "large-reference audit JSON byte cap exceeded";
                    return result;
                }
                totalBytes += serialized.size();
                ++rowIndex;
            }

            std::string output;
            output.reserve(totalBytes);
            rowIndex = 0u;
            for (const auto& row : audit.Rows()) {
                const auto serialized = RowJson(row);
                if (serialized.size() > limits.maximumBytes - output.size()) {
                    result.status = LargeReferenceAuditJsonStatus::resourceLimit;
                    result.rowIndex = rowIndex;
                    result.error = "large-reference audit JSON byte cap exceeded";
                    return result;
                }
                output += serialized;
                ++rowIndex;
            }
            result.status = LargeReferenceAuditJsonStatus::ready;
            result.json = std::move(output);
            return result;
        } catch (const std::bad_alloc&) {
            result.status = LargeReferenceAuditJsonStatus::allocationFailure;
            result.rowIndex = rowIndex;
            result.error.clear();
            result.json.clear();
            return result;
        } catch (const std::length_error&) {
            result.status = LargeReferenceAuditJsonStatus::allocationFailure;
            result.rowIndex = rowIndex;
            result.error.clear();
            result.json.clear();
            return result;
        }
    }
}
