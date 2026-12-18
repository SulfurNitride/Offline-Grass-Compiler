#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace grass_oracle::collision_probe
{
    // Schema 22 is the frozen historical SetRotation experiment contract.
    // Schema 23 is the first contract emitted by this source and carries the
    // controlled trace-discriminator marker. Schema 24 is a separate,
    // m00-largest controlled discriminator contract; readers keep both older
    // values explicit and new output must never silently redefine them.
    inline constexpr std::uint32_t kLegacyCaptureSchemaVersion = 22u;
    inline constexpr std::uint32_t kCaptureSchemaVersion = 23u;
    inline constexpr std::uint32_t kM00CaptureSchemaVersion = 24u;
    // Schema 25 is a closed branch-triad experiment. It is never inferred
    // from a schema-23 trace or schema-24 m00 marker.
    inline constexpr std::uint32_t kBranchTriadCaptureSchemaVersion = 25u;
    inline constexpr std::array<std::uint32_t, 9>
        kControlledBranchTriadM00OwnerWorldRotationBits{
            0x3F7FF2CDu, 0xBC8E7680u, 0xBC2415DEu,
            0xBC8B1350u, 0xBF7FC21Eu, 0x3D23CD5Bu,
            0xBC2F532Cu, 0xBD2312A1u, 0xBF7FC848u};
    inline constexpr std::array<std::uint32_t, 9>
        kControlledBranchTriadM11OwnerWorldRotationBits{
            0xBF7F81B2u, 0xBC97FF7Cu, 0xBD728F66u,
            0xBCA2ADEAu, 0x3F7FE3EBu, 0x3CB02D22u,
            0x3D70D260u, 0x3CB9786Cu, 0xBF7F7DD0u};
    inline constexpr std::array<std::uint32_t, 9>
        kControlledBranchTriadM22OwnerWorldRotationBits{
            0xBF7FF26Au, 0xBC1400E6u, 0xBC958BA8u,
            0x3C1F5728u, 0xBF7FCD20u, 0xBD1C60E1u,
            0xBC929AAAu, 0xBD1D12BDu, 0x3F7FC54Bu};
    // The development-only through-path experiment calls the already verified
    // SetRotation target with a finite discriminator corpus. Matrix output
    // lanes are the three complete hkMatrix3 columns (XYZW, column-major);
    // motion translation is recorded separately for each sample.
    inline constexpr std::size_t kSetRotationExperimentSampleCount = 13u;
    inline constexpr std::size_t kSetRotationExperimentQuaternionLaneCount =
        4u;
    inline constexpr std::size_t kSetRotationExperimentMatrixLaneCount = 12u;
    // Phase-A caller-local range observation.  These are sizes only; no
    // address-derived value is ever retained in a capture.
    inline constexpr std::size_t kSetRotationSourceRangeBytes = 16u;
    inline constexpr std::size_t kSetRotationDestinationRangeBytes = 48u;
    inline constexpr std::string_view
        kSetRotationRangeNonaliasObservationKind =
            "verified-caller-source-destination-range-nonalias";
    inline constexpr std::size_t kSetRotationConstantOperandCount = 3u;
    inline constexpr std::size_t kSetRotationConstantOperandWordCount = 4u;
    inline constexpr std::size_t kSetRotationConstantOperandBitCount =
        kSetRotationConstantOperandCount * kSetRotationConstantOperandWordCount;
    inline constexpr std::size_t kSetRotationMxcsrBoundaryCount = 3u;
    inline constexpr std::array<std::uint64_t,
                                kSetRotationConstantOperandCount>
        kSetRotationConstantOperandRvas{
            0x193B300u, 0x193AF40u, 0x193B310u};
    inline constexpr std::size_t kSetRotationAbiObserverSampleCount =
        kSetRotationExperimentSampleCount;
    inline constexpr std::size_t kSetRotationAbiObserverXmmRegisterCount =
        16u;
    inline constexpr std::size_t kSetRotationAbiObserverXmmLaneCount = 4u;
    inline constexpr std::size_t kSetRotationAbiObserverXmmValueCount =
        kSetRotationAbiObserverSampleCount *
        kSetRotationAbiObserverXmmRegisterCount *
        kSetRotationAbiObserverXmmLaneCount;
    inline constexpr std::size_t kSetRotationAbiObserverGprRegisterCount =
        16u;
    inline constexpr std::size_t kSetRotationAbiObserverGprRoleCount =
        kSetRotationAbiObserverSampleCount *
        kSetRotationAbiObserverGprRegisterCount;
    inline constexpr std::uint8_t kAbiObserverRoleNone = 0u;
    inline constexpr std::uint8_t kAbiObserverRoleMotionPointer = 1u << 0u;
    inline constexpr std::uint8_t kAbiObserverRoleQuaternionPointer = 1u << 1u;
    inline constexpr std::uint8_t kAbiObserverRoleReadableCandidate = 1u << 2u;
    inline constexpr std::array<std::uint32_t,
                                kSetRotationExperimentSampleCount *
                                    kSetRotationExperimentQuaternionLaneCount>
        kSetRotationExperimentInputQuaternionBits{
            // identity
            0x00000000u, 0x00000000u, 0x00000000u, 0x3F800000u,
            // +90 degree axis inputs represented by fixed binary32 values
            0x3F3504F3u, 0x00000000u, 0x00000000u, 0x3F3504F3u,
            0x00000000u, 0x3F3504F3u, 0x00000000u, 0x3F3504F3u,
            0x00000000u, 0x00000000u, 0x3F3504F3u, 0x3F3504F3u,
            // Original pine04 motion quaternion (captured, not guessed).
            0x3EFFEE83u, 0xBEFFDDB4u, 0x3F001030u, 0x3F0009B1u,
            // Finite mixed-sign comparator input (norm squared 0.99;
            // deliberately not normalized by the observer).
            0x3E99999Au, 0xBECCCCCDu, 0x3F000000u, 0x3F333333u,
            // Reviewed finite discriminator extensions: sign, negative-W,
            // norm, layout, and W=0 controls. These are aggregate
            // SetRotation-output probes, not native branch claims.
            // Negative-Z counterpart of the fixed binary32 axis input.
            0x00000000u, 0x00000000u, 0x3F3504F3u, 0xBF3504F3u,
            // Mixed input with negative W.
            0x3E99999Au, 0xBECCCCCDu, 0x3F000000u, 0xBF333333u,
            // Sign/component permutation.
            0xBE99999Au, 0x3ECCCCCDu, 0xBF000000u, 0x3F333333u,
            // Mixed finite norm below one.
            0x3E4CCCCDu, 0x3ECCCCCDu, 0x3F0CCCCDu, 0x3F333333u,
            // Finite unit-scale permutation.
            0x3ECCCCCDu, 0x3F4CCCCDu, 0x3E4CCCCDu, 0x3ECCCCCDu,
            // Finite W=0 mixed input.
            0x3F4CCCCDu, 0xBF19999Au, 0x00000000u, 0x00000000u,
            // Finite norm-above-one input.
            0x3F99999Au, 0xBECCCCCDu, 0x3E99999Au, 0x3F333333u};
    inline constexpr std::string_view kCapsulePine05FixturePath =
        "meshes/landscape/trees/treepineforest05.nif";
    inline constexpr std::string_view kCapsulePine04FixturePath =
        "meshes/landscape/trees/treepineforest04.nif";
    inline constexpr std::string_view kControlledTraceFixturePath =
        "meshes/landscape/trees/treepineforest05.nif";
    // Public trace-positive discriminator matrix.  This is the only owner
    // matrix accepted by the explicitly enabled controlled-trace role.
    inline constexpr std::array<std::uint32_t, 9>
        kControlledTraceOwnerWorldRotationBits{
            0x3DCCF3BFu, 0xBF7EB702u, 0x00000000u,
            0x3F7EB702u, 0x3DCCF3BFu, 0x00000000u,
            0x00000000u, 0x00000000u, 0x3F800000u };
    // Public finite scale-one rotation, rounded once to binary32. Its
    // diagonal is strictly m00-largest and its trace is non-positive; no
    // diagonal tie or trace-positive shortcut is involved.
    inline constexpr std::array<std::uint32_t, 9>
        kControlledM00OwnerWorldRotationBits{
            0x3E860DCAu, 0x3F1197EEu, 0xBF479D4Du,
            0xBE8F3FF6u, 0xBF3A7F5Du, 0xBF2013A2u,
            0xBF6C75B9u, 0x3EC385A4u, 0xBD0183C6u };
    inline constexpr std::string_view kControlledM00ObservationKind =
        "verified-largest-diagonal-m00-owner-rotation";
    inline constexpr std::string_view kCapsuleTranslatedFixturePath =
        "meshes/dlc01/landscape/plants/dlc1treepinefallenbranch01.nif";
    inline constexpr std::string_view kCapsuleFish04FixturePath =
        "meshes/critters/fish/pond fish/pondfish04.nif";
    inline constexpr std::string_view kCapsuleKagrumezFixturePath =
        "meshes/dlc02/clutter/quest/kagrumezcontrolgeminv01.nif";
    // Project-owned orthonormal transform chosen to expose binary32
    // association differences while remaining independent of game assets.
    // Rotation is three XYZ columns; translation is XYZ.
    inline constexpr std::array<std::uint32_t, 9>
        kCapsuleDistinguishingRotationBits{
            0x3EB851ECu, 0x3EF5C28Fu, 0xBF4CCCCDu,
            0xBF4CCCCDu, 0x3F19999Au, 0x00000000u,
            0x3EF5C28Fu, 0x3F23D70Au, 0x3F19999Au };
    inline constexpr std::array<std::uint32_t, 3>
        kCapsuleDistinguishingTranslationBits{
            0x42F68000u, 0xC25E0000u, 0x3D000000u };
    // Nine fixed shape-local XYZ rays extend the schema-9 body/miss/cap-B
    // corpus with reverse cap-A, inside-start, oblique-body, near-axis,
    // clipped-body, and shortened-end cases. W is positive zero, collision
    // filter storage is zero, and the collection filter is null.
    inline constexpr std::size_t kCapsuleRayCount = 9u;
    inline constexpr std::size_t kCapsuleRayHierarchyDepth = 8u;
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount * 3u>
        kCapsuleRayFromBits{
        0x00000000u, 0x40800000u, 0x00000000u,
        0x00000000u, 0x40800000u, 0x40800000u,
        0xC0800000u, 0x00000000u, 0x00000000u,
        0x41F00000u, 0x00000000u, 0x00000000u,
        0x00000000u, 0x00000000u, 0x00000000u,
        0x40800000u, 0x40800000u, 0x3E4CCCCDu,
        0x41F00000u, 0x3E800000u, 0x00000000u,
        0x00000000u, 0x40800000u, 0x00000000u,
        0x00000000u, 0x40800000u, 0x00000000u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount * 3u>
        kCapsuleRayToBits{
        0x00000000u, 0xC0800000u, 0x00000000u,
        0x00000000u, 0xC0800000u, 0x40800000u,
        0x41F00000u, 0x00000000u, 0x00000000u,
        0xC0800000u, 0x00000000u, 0x00000000u,
        0x00000000u, 0x40800000u, 0x00000000u,
        0x40800000u, 0xC0800000u, 0xBE4CCCCDu,
        0xC0800000u, 0x3E800000u, 0x00000000u,
        0x00000000u, 0xC0800000u, 0x00000000u,
        0x00000000u, 0x3F333333u, 0x00000000u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleRayInitialFractionBits{
            0x3F800000u, 0x3F800000u, 0x3F800000u,
            0x3F800000u, 0x3F800000u, 0x3F800000u,
            0x3F800000u, 0x3E800000u, 0x3F800000u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsulePineRayHitBits{
            1u, 0u, 1u, 1u, 0u, 1u, 1u, 0u, 0u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsulePine05RayExtraInfoBits{
            2u, UINT32_MAX, 1u, 0u, UINT32_MAX,
            2u, 2u, UINT32_MAX, UINT32_MAX };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsulePine04RayExtraInfoBits{
            2u, UINT32_MAX, 1u, 0u, UINT32_MAX,
            2u, 0u, UINT32_MAX, UINT32_MAX };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleTranslatedRayHitBits{
            1u, 0u, 1u, 1u, 0u, 0u, 1u, 1u, 1u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleTranslatedRayExtraInfoBits{
            0u, UINT32_MAX, 2u, 2u, UINT32_MAX,
            UINT32_MAX, 2u, 0u, 0u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleFish04RayHitBits{
            1u, 0u, 1u, 1u, 0u, 0u, 0u, 0u, 0u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleFish04RayExtraInfoBits{
            2u, UINT32_MAX, 1u, 0u, UINT32_MAX,
            UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleKagrumezRayHitBits{
            1u, 0u, 1u, 1u, 0u, 0u, 0u, 0u, 0u };
    inline constexpr std::array<std::uint32_t, kCapsuleRayCount>
        kCapsuleKagrumezRayExtraInfoBits{
            2u, UINT32_MAX, 2u, 2u, UINT32_MAX,
            UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
    inline constexpr std::size_t kMaximumModelPathBytes = 512u;
    inline constexpr std::size_t kMaximumSceneObjects = 4096u;
    inline constexpr std::size_t kMaximumSceneDepth = 128u;
    inline constexpr std::size_t kMaximumArrayElements = 1u << 20u;
    inline constexpr std::size_t kMaximumArrayBytes = 64u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumMoppBytes = 16u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumShapeVtableTargets = 32u;
    inline constexpr std::size_t kMaximumShapeRttiBases = 16u;
    inline constexpr std::size_t kMaximumCodeRanges = 64u;
    inline constexpr std::size_t kMaximumCodeRangeBytes = 256u * 1024u;
    inline constexpr std::size_t kMaximumCodeAggregateBytes = 4u * 1024u * 1024u;
    inline constexpr std::size_t kMaximumDirectJumpHops = 8u;

    enum class CaptureStatus : std::uint8_t
    {
        ready,
        invalidInput,
        demandError,
        unsupportedType,
        unreadable,
        truncated,
        mutation,
    };

    struct ModelPathResult
    {
        bool valid{};
        std::string normalized;
        std::string error;
    };

    [[nodiscard]] ModelPathResult NormalizeModelPath(std::string_view path);

    struct ArraySummary
    {
        std::uint32_t count{};
        std::uint32_t capacity{};
        std::string digest;
    };

    struct TransformSummary
    {
        std::array<std::uint32_t, 4> translation{};
        std::array<std::uint32_t, 4> rotation{};
        std::array<std::uint32_t, 4> scale{};

        [[nodiscard]] friend bool operator==(
            const TransformSummary&,
            const TransformSummary&) = default;
    };

    struct ChunkSummary
    {
        std::uint16_t transformIndex{};
        std::uint32_t materialInfo{};

        [[nodiscard]] friend bool operator==(
            const ChunkSummary&,
            const ChunkSummary&) = default;
    };

    struct VtableTargetSummary
    {
        std::uint64_t rva{};
        std::string classification;

        [[nodiscard]] friend bool operator==(
            const VtableTargetSummary&,
            const VtableTargetSummary&) = default;
    };

    struct CodeRangeSummary
    {
        std::string role;
        std::uint64_t targetRva{};
        std::uint64_t beginRva{};
        std::uint64_t endRva{};
        std::uint32_t size{};
        std::string digest;
        bool rawDumpWritten{};

        [[nodiscard]] friend bool operator==(
            const CodeRangeSummary&,
            const CodeRangeSummary&) = default;
    };

    struct RttiBaseSummary
    {
        std::string typeName;
        std::int32_t mdisp{};
        std::int32_t pdisp{};
        std::int32_t vdisp{};
        std::uint32_t attributes{};

        [[nodiscard]] friend bool operator==(
            const RttiBaseSummary&,
            const RttiBaseSummary&) = default;
    };

    struct ModuleRvaResult
    {
        bool valid{};
        std::uint64_t rva{};
        std::string error;
    };

    struct MoppVtableCandidate
    {
        std::uint64_t rva{};
        std::string_view name;
        std::uint64_t addressLibraryId{};
    };

    enum class MoppVtableMatchKind : std::uint8_t
    {
        none,
        unique,
        ambiguous,
    };

    struct MoppVtableMatch
    {
        MoppVtableMatchKind kind{ MoppVtableMatchKind::none };
        std::uint32_t matchCount{};
        std::string_view name;
        std::uint64_t addressLibraryId{};
    };

    struct MsvcRttiHeaderValidationResult
    {
        bool valid{};
        std::string error;
    };

    [[nodiscard]] ModuleRvaResult NormalizeModuleRva(
        std::uintptr_t moduleBase,
        std::uintptr_t moduleEnd,
        std::uintptr_t address);

    // Validate an exclusive live-code interval against one audited segment.
    // No interval arithmetic is performed here, so UINTPTR_MAX boundaries
    // remain safe for parser and runtime callers alike.
    [[nodiscard]] bool IsWholeRangeInSegment(
        std::uintptr_t begin,
        std::uintptr_t end,
        std::uintptr_t segmentBegin,
        std::uintptr_t segmentEnd);

    [[nodiscard]] bool IsAggregateWithinLimit(
        std::size_t aggregate,
        std::size_t addition,
        std::size_t limit);

    [[nodiscard]] MoppVtableMatch MatchMoppVtableRva(
        std::uint64_t observedRva,
        std::span<const MoppVtableCandidate> candidates);

    [[nodiscard]] MsvcRttiHeaderValidationResult ValidateMsvcRttiHeaders(
        std::uint32_t locatorSignature,
        std::uint32_t locatorSelfRva,
        std::uint64_t locatorRva,
        std::uint32_t hierarchySignature);

    [[nodiscard]] bool IsTerminatedVtablePrefix(
        std::size_t capturedCount,
        bool terminationObserved,
        std::size_t maximumCount);

    struct CaptureRecord
    {
        CaptureStatus status{ CaptureStatus::invalidInput };
        std::string modelPath;
        std::uint32_t demandError{};
        bool rootPresent{};
        bool rootParentNull{};
        bool rootUserDataNull{};
        std::uint32_t sceneObjectCount{};
        std::uint32_t maximumDepth{};
        std::uint32_t collisionOwnerCount{};
        std::string collisionObjectType;
        std::string bodyType;
        std::string nativeRigidType;
        std::string nativeRootShapeType;
        std::string moppType;
        std::string compressedShapeType;
        std::string nativeRootShapeVtableModule;
        std::uint64_t nativeRootShapeVtableRva{};
        std::string nativeRootShapeVtableMatch;
        std::uint64_t nativeRootShapeVtableAddressLibraryId{};
        // True only when the bounded target prefix observed an in-range
        // terminating sentinel/non-executable entry; it never means that the
        // complete C++ vtable was captured.
        bool nativeRootShapeVtableTargetsComplete{};
        std::vector<VtableTargetSummary> nativeRootShapeVtableTargets;
        std::string nativeRootShapeVtableDigest;
        std::string nativeRootShapeRttiType;
        std::vector<RttiBaseSummary> nativeRootShapeRttiBases;
        std::string nativeRootShapeIdentityError;
        bool nativeRootShapeContainerPresent{};
        std::string nativeRootShapeContainerType;
        std::uint64_t nativeRootShapeContainerVtableRva{};
        std::string nativeRootShapeContainerVtableMatch;
        std::int64_t nativeRootShapeContainerOffset{};
        std::uint32_t nativeRootShapeContainerChildOffset{};
        bool nativeRootShapeChildPresent{};
        std::uint32_t nativeRootShapeChildRuntimeType{};
        std::uint64_t nativeRootShapeChildVtableRva{};
        std::string nativeRootShapeChildVtableMatch;
        bool nativeRootShapeChildUserDataPresent{};
        std::uint64_t nativeRootShapeChildUserDataVtableRva{};
        std::string nativeRootShapeChildUserDataVtableMatch;
        bool nativeRootShapeContainerVtableTargetsComplete{};
        std::vector<VtableTargetSummary> nativeRootShapeContainerVtableTargets;
        std::string nativeRootShapeContainerVtableDigest;
        std::vector<CodeRangeSummary> nativeRootShapeCodeRanges;
        bool collisionSceneObjectMatches{};
        bool collisionOwnerTransformsPresent{};
        std::array<std::uint32_t, 9> collisionOwnerLocalRotationBits{};
        std::array<std::uint32_t, 3> collisionOwnerLocalTranslationBits{};
        std::uint32_t collisionOwnerLocalScaleBits{};
        std::array<std::uint32_t, 9> collisionOwnerWorldRotationBits{};
        std::array<std::uint32_t, 3> collisionOwnerWorldTranslationBits{};
        std::uint32_t collisionOwnerWorldScaleBits{};
        bool bodyWorldNull{};
        bool bodyUserDataNull{};
        bool nativeRigidVtableMatched{};
        bool nativeRigidMotionTransformPresent{};
        std::array<std::uint32_t, 9> nativeRigidMotionRotationBits{};
        std::array<std::uint32_t, 3> nativeRigidMotionTranslationBits{};
        bool nativeRigidMotionQuaternionsPresent{};
        std::array<std::uint32_t, 4> nativeRigidMotionQuaternion0Bits{};
        std::array<std::uint32_t, 4> nativeRigidMotionQuaternion1Bits{};
        bool nativeRigidMotionRotationResetPresent{};
        std::array<std::uint32_t, 9>
            nativeRigidMotionIdentityResetRotationBits{};
        std::array<std::uint32_t, 4>
            nativeRigidMotionIdentityResetQuaternion0Bits{};
        std::array<std::uint32_t, 4>
            nativeRigidMotionIdentityResetQuaternion1Bits{};
        std::array<std::uint32_t, 9>
            nativeRigidMotionRestoredRotationBits{};
        std::array<std::uint32_t, 4>
            nativeRigidMotionRestoredQuaternion0Bits{};
        std::array<std::uint32_t, 4>
            nativeRigidMotionRestoredQuaternion1Bits{};
        bool nativeRigidMotionSetRotationExperimentPresent{};
        bool nativeRigidMotionSetRotationTraceDiscriminatorPresent{};
        std::string nativeRigidMotionSetRotationTraceDiscriminatorObservationKind;
        bool nativeRigidMotionSetRotationM00DiscriminatorPresent{};
        std::string nativeRigidMotionSetRotationM00DiscriminatorObservationKind;
        bool nativeRigidMotionSetRotationBranchTriadPresent{};
        std::string nativeRigidMotionSetRotationBranchTriadRole;
        std::string nativeRigidMotionSetRotationBranchTriadBranch;
        std::string nativeRigidMotionSetRotationBranchTriadObservationKind;
        std::array<std::uint32_t, 9>
            nativeRigidMotionSetRotationBranchTriadMatrixBits{};
        // This is deliberately explicit: the experiment observes the
        // verified SetRotation target's public motion-state I/O. It does not
        // claim a directly observed helper ABI.
        std::string nativeRigidMotionSetRotationExperimentObservationKind;
        std::uint32_t nativeRigidMotionSetRotationExperimentSampleCount{};
        std::array<std::uint32_t, kSetRotationExperimentMatrixLaneCount>
            nativeRigidMotionSetRotationExperimentOriginalMatrixBits{};
        std::array<std::uint32_t, kSetRotationExperimentMatrixLaneCount>
            nativeRigidMotionSetRotationExperimentRestoredMatrixBits{};
        std::array<std::uint32_t,
                   kSetRotationExperimentSampleCount *
                       kSetRotationExperimentQuaternionLaneCount>
            nativeRigidMotionSetRotationExperimentInputQuaternionBits{};
        std::array<std::uint32_t,
                   kSetRotationExperimentSampleCount *
                       kSetRotationExperimentMatrixLaneCount>
            nativeRigidMotionSetRotationExperimentOutputMatrixBits{};
        std::array<std::uint32_t,
                   kSetRotationExperimentSampleCount * 3u>
            nativeRigidMotionSetRotationExperimentOutputTranslationBits{};
        // Schema-22 Phase-A caller-local range evidence. These fields are
        // populated only by the explicitly enabled private experiment. No
        // address, pointer, delta, or memory content is serialized.
        bool nativeRigidMotionSetRotationRangeNonaliasPresent{};
        std::string nativeRigidMotionSetRotationRangeNonaliasObservationKind;
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasSampleCount{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount{};
        std::uint32_t nativeRigidMotionSetRotationRangeNonaliasRefusalCount{};
        // Schema-22 private SetRotation evidence. These fields are populated
        // only by the explicitly enabled private experiment. Constant bytes
        // are emitted only in the ignored private log; the public record
        // retains their source RVAs, SHA-256 values, and little-endian words.
        bool nativeRigidMotionSetRotationConstantOperandsPresent{};
        std::string nativeRigidMotionSetRotationConstantOperandsObservationKind;
        std::string nativeRigidMotionSetRotationConstantOperandsSectionKind;
        std::array<std::uint64_t, kSetRotationConstantOperandCount>
            nativeRigidMotionSetRotationConstantOperandRvas{};
        std::array<std::string, kSetRotationConstantOperandCount>
            nativeRigidMotionSetRotationConstantOperandDigests{};
        std::array<std::uint32_t, kSetRotationConstantOperandBitCount>
            nativeRigidMotionSetRotationConstantOperandBits{};
        bool nativeRigidMotionSetRotationMxcsrPresent{};
        std::string nativeRigidMotionSetRotationMxcsrObservationKind;
        // Boundary order is initial identity reset, initial original restore,
        // and final original restoration. Each pair is captured on the same
        // owner thread immediately around the call.
        std::array<std::uint32_t, kSetRotationMxcsrBoundaryCount>
            nativeRigidMotionSetRotationMxcsrBoundaryPre{};
        std::array<std::uint32_t, kSetRotationMxcsrBoundaryCount>
            nativeRigidMotionSetRotationMxcsrBoundaryPost{};
        std::array<std::uint32_t, kSetRotationExperimentSampleCount>
            nativeRigidMotionSetRotationMxcsrIdentityResetPre{};
        std::array<std::uint32_t, kSetRotationExperimentSampleCount>
            nativeRigidMotionSetRotationMxcsrIdentityResetPost{};
        std::array<std::uint32_t, kSetRotationExperimentSampleCount>
            nativeRigidMotionSetRotationMxcsrSamplePre{};
        std::array<std::uint32_t, kSetRotationExperimentSampleCount>
            nativeRigidMotionSetRotationMxcsrSamplePost{};
        bool nativeRigidMotionSetRotationAbiObserverPresent{};
        // Normalized helper entry/exit evidence only: no raw GPR/object
        // addresses or code bytes are retained. Pointer roles are bounded
        // masks and SIMD state is retained only as exact numeric lanes.
        std::string nativeRigidMotionSetRotationAbiObserverObservationKind;
        std::uint32_t nativeRigidMotionSetRotationAbiObserverSampleCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverPostAcceptedCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverReturnMismatchCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverReentrantRejectCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverThreadRejectCount{};
        std::uint32_t nativeRigidMotionSetRotationAbiObserverOverflowRejectCount{};
        std::uint64_t nativeRigidMotionSetRotationAbiObserverEntrySiteRva{};
        std::uint64_t nativeRigidMotionSetRotationAbiObserverPostSiteRva{};
        std::uint64_t nativeRigidMotionSetRotationAbiObserverExpectedReturnRva{};
        std::array<std::uint64_t, kSetRotationAbiObserverSampleCount>
            nativeRigidMotionSetRotationAbiObserverEntryRipRvas{};
        std::array<std::uint64_t, kSetRotationAbiObserverSampleCount>
            nativeRigidMotionSetRotationAbiObserverPostRipRvas{};
        std::array<std::uint64_t, kSetRotationAbiObserverSampleCount>
            nativeRigidMotionSetRotationAbiObserverEntryReturnRvas{};
        std::array<std::uint32_t, kSetRotationAbiObserverSampleCount>
            nativeRigidMotionSetRotationAbiObserverEntryMxcsr{};
        std::array<std::uint32_t, kSetRotationAbiObserverSampleCount>
            nativeRigidMotionSetRotationAbiObserverPostMxcsr{};
        std::array<std::uint8_t, kSetRotationAbiObserverGprRoleCount>
            nativeRigidMotionSetRotationAbiObserverEntryGprRoles{};
        std::array<std::uint8_t, kSetRotationAbiObserverGprRoleCount>
            nativeRigidMotionSetRotationAbiObserverPostGprRoles{};
        std::array<std::uint32_t, kSetRotationAbiObserverXmmValueCount>
            nativeRigidMotionSetRotationAbiObserverEntryXmmBits{};
        std::array<std::uint32_t, kSetRotationAbiObserverXmmValueCount>
            nativeRigidMotionSetRotationAbiObserverPostXmmBits{};
        bool nativeRigidMotionSetRotationTargetPresent{};
        std::uint64_t nativeRigidMotionSetRotationSlotRva{};
        std::uint64_t nativeRigidMotionSetRotationResolvedRva{};
        std::uint32_t nativeRigidMotionSetRotationDirectJumpCount{};
        std::array<std::uint64_t, kMaximumDirectJumpHops>
            nativeRigidMotionSetRotationDirectJumpRvas{};
        bool nativeRigidMotionSetRotationQuaternionHelperPresent{};
        std::uint64_t nativeRigidMotionSetRotationQuaternionHelperRva{};
        std::uint64_t nativeRigidMotionSetRotationQuaternionHelperCallRva{};
        std::uint32_t
            nativeRigidMotionSetRotationQuaternionHelperClosureCount{};
        std::array<std::uint64_t, kMaximumDirectJumpHops>
            nativeRigidMotionSetRotationQuaternionHelperClosureRvas{};
        bool nativeRootShapePresent{};
        std::uint32_t nativeRootShapeRuntimeType{};
        bool nativeCapsuleFieldsPresent{};
        std::uint32_t nativeCapsuleRadiusBits{};
        std::array<std::uint32_t, 4> nativeCapsuleVertexABits{};
        std::array<std::uint32_t, 4> nativeCapsuleVertexBBits{};
        bool nativeCapsuleAabbsPresent{};
        std::uint32_t nativeCapsuleAabbToleranceBits{};
        std::array<std::uint32_t, 3> nativeCapsuleIdentityAabbMinBits{};
        std::array<std::uint32_t, 3> nativeCapsuleIdentityAabbMaxBits{};
        std::array<std::uint32_t, 3> nativeCapsuleMotionAabbMinBits{};
        std::array<std::uint32_t, 3> nativeCapsuleMotionAabbMaxBits{};
        bool nativeCapsuleDistinguishingAabbPresent{};
        std::array<std::uint32_t, 9>
            nativeCapsuleDistinguishingRotationBits{};
        std::array<std::uint32_t, 3>
            nativeCapsuleDistinguishingTranslationBits{};
        std::array<std::uint32_t, 3>
            nativeCapsuleDistinguishingAabbMinBits{};
        std::array<std::uint32_t, 3>
            nativeCapsuleDistinguishingAabbMaxBits{};
        bool nativeCapsuleRaysPresent{};
        std::array<std::uint32_t, kCapsuleRayCount * 3u>
            nativeCapsuleRayFromBits{};
        std::array<std::uint32_t, kCapsuleRayCount * 3u>
            nativeCapsuleRayToBits{};
        std::array<std::uint32_t, kCapsuleRayCount>
            nativeCapsuleRayInitialFractionBits{};
        std::array<std::uint32_t, kCapsuleRayCount>
            nativeCapsuleRayHitBits{};
        std::array<std::uint32_t, kCapsuleRayCount * 3u>
            nativeCapsuleRayNormalBits{};
        std::array<std::uint32_t, kCapsuleRayCount>
            nativeCapsuleRayFractionBits{};
        std::array<std::uint32_t, kCapsuleRayCount>
            nativeCapsuleRayExtraInfoBits{};
        std::array<std::uint32_t, kCapsuleRayCount>
            nativeCapsuleRayShapeKeyBits{};
        std::array<std::uint32_t,
                   kCapsuleRayCount * kCapsuleRayHierarchyDepth>
            nativeCapsuleRayHierarchyKeyBits{};
        std::array<std::uint32_t, kCapsuleRayCount>
            nativeCapsuleRayHierarchyIndexBits{};
        std::uint32_t nativeWorldScaleBits{};
        std::uint32_t nativeWorldScaleInverseBits{};
        bool moppChildPresent{};
        bool compressedWrapperPresent{};
        bool compressedDataPresent{};
        std::uint32_t collisionFlags{};
        std::uint32_t moppDataBytes{};
        std::string moppDigest;
        std::array<std::uint32_t, 4> moppCodeInfo{};
        ArraySummary materials32;
        ArraySummary materials16;
        ArraySummary materials8;
        ArraySummary transforms;
        ArraySummary bigVertices;
        ArraySummary bigTriangles;
        ArraySummary chunks;
        ArraySummary convexPieces;
        std::vector<TransformSummary> transformValues;
        std::vector<ChunkSummary> chunkValues;
        std::string error;
    };

    struct CaptureValidationResult
    {
        bool valid{};
        std::string error;
    };

    [[nodiscard]] CaptureValidationResult ValidateCapture(
        const CaptureRecord& capture);

    [[nodiscard]] std::string CaptureStatusName(CaptureStatus status);

    // The digest excludes modelPath and error so repeated captures can be
    // compared as normalized semantic records without ASLR-dependent data.
    [[nodiscard]] std::string SemanticDigest(const CaptureRecord& capture);

    // A bounded diagnostic digest is available for incomplete captures too;
    // it is evidence of repeatability, not a claim that the chain is ready.
    [[nodiscard]] std::string DiagnosticDigest(const CaptureRecord& capture);

    [[nodiscard]] bool SemanticallyEqual(
        const CaptureRecord& left,
        const CaptureRecord& right);

    // Produces one bounded private NDJSON record. It intentionally contains
    // hashes, counts, and fixed-width field bits, never native addresses or
    // opaque MOPP bytes.
    [[nodiscard]] std::string ToJson(const CaptureRecord& capture);

    [[nodiscard]] std::string Sha256Hex(std::span<const std::byte> bytes);

    // Fixed-storage digest for code-snapshot checks while other threads are
    // quiesced. This performs no heap allocation or string formatting.
    [[nodiscard]] std::array<std::uint8_t, 32u> Sha256Bytes(
        std::span<const std::byte> bytes) noexcept;
}
