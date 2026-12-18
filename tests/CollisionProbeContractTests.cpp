#include "CollisionProbeContract.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
    using namespace grass_oracle::collision_probe;

    void Require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    std::string Digest(std::string_view value)
    {
        return Sha256Hex(std::as_bytes(std::span<const char>(
            value.data(), value.size())));
    }

    ArraySummary Array(std::uint32_t count)
    {
        return ArraySummary{ count, count, Digest("array") };
    }

    CaptureRecord ReadyCapture()
    {
        CaptureRecord capture{};
        capture.status = CaptureStatus::ready;
        capture.modelPath = std::string(kCapsulePine05FixturePath);
        capture.rootPresent = true;
        capture.rootParentNull = true;
        capture.rootUserDataNull = true;
        capture.sceneObjectCount = 2u;
        capture.maximumDepth = 1u;
        capture.collisionOwnerCount = 1u;
        capture.collisionObjectType = "bhkCollisionObject";
        capture.bodyType = "bhkRigidBody";
        capture.nativeRigidType = "hkpRigidBody";
        capture.nativeRootShapeType = "hkpMoppBvTreeShape";
        capture.moppType = "hkpMoppBvTreeShape";
        capture.compressedShapeType = "hkpCompressedMeshShape";
        capture.nativeRootShapeVtableModule = "SkyrimSE.exe";
        capture.nativeRootShapeVtableRva = 0x17ABF60u;
        capture.nativeRootShapeVtableMatch = "hkpMoppBvTreeShape";
        capture.nativeRootShapeVtableAddressLibraryId = 227767u;
        capture.nativeRootShapeVtableTargetsComplete = false;
        capture.nativeRootShapeVtableTargets.push_back(
            VtableTargetSummary{ 0x1000u, "module-executable" });
        capture.nativeRootShapeVtableTargets.push_back(
            VtableTargetSummary{ 0x2000u, "module-non-executable" });
        capture.nativeRootShapeVtableDigest = Digest("vtable");
        capture.nativeRootShapeRttiType = ".?AVhkpMoppBvTreeShape@@";
        capture.nativeRootShapeRttiBases.push_back(
            RttiBaseSummary{
                ".?AVhkpMoppBvTreeShape@@", 0, -1, 0, 0u });
        capture.nativeRootShapeContainerPresent = true;
        capture.nativeRootShapeContainerType = "hkpSingleShapeContainer";
        capture.nativeRootShapeContainerVtableRva = 0x17A9028u;
        capture.nativeRootShapeContainerVtableMatch =
            "hkpSingleShapeContainer";
        capture.nativeRootShapeContainerOffset = 0x50;
        capture.nativeRootShapeContainerChildOffset = 0x8u;
        capture.nativeRootShapeChildPresent = true;
        capture.nativeRootShapeChildRuntimeType = 15u;
        capture.nativeRootShapeChildVtableRva = 0x1862750u;
        capture.nativeRootShapeChildVtableMatch = "hkpCompressedMeshShape";
        capture.nativeRootShapeChildUserDataPresent = true;
        capture.nativeRootShapeChildUserDataVtableRva = 0x1832250u;
        capture.nativeRootShapeChildUserDataVtableMatch =
            "bhkCompressedMeshShape";
        capture.nativeRootShapeCodeRanges.push_back(
            CodeRangeSummary{
                "synthetic-root",
                0x3000u,
                0x3000u,
                0x3010u,
                16u,
                Digest("code-range"),
                false,
            });
        capture.collisionSceneObjectMatches = true;
        capture.collisionOwnerTransformsPresent = true;
        capture.collisionOwnerLocalRotationBits = {
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        capture.collisionOwnerLocalScaleBits = 0x3F800000u;
        capture.collisionOwnerWorldRotationBits =
            capture.collisionOwnerLocalRotationBits;
        capture.collisionOwnerWorldScaleBits = 0x3F800000u;
        capture.bodyWorldNull = true;
        capture.bodyUserDataNull = true;
        capture.nativeRigidVtableMatched = true;
        capture.nativeRigidMotionTransformPresent = true;
        capture.nativeRigidMotionRotationBits = {
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        capture.nativeRigidMotionQuaternionsPresent = true;
        capture.nativeRigidMotionQuaternion0Bits = {
            0u, 0u, 0u, 0x3F800000u };
        capture.nativeRigidMotionQuaternion1Bits =
            capture.nativeRigidMotionQuaternion0Bits;
        capture.nativeRootShapePresent = true;
        capture.nativeRootShapeRuntimeType = 10u;
        capture.moppChildPresent = true;
        capture.compressedWrapperPresent = true;
        capture.compressedDataPresent = true;
        capture.collisionFlags = 1u;
        capture.moppDataBytes = 4u;
        capture.moppDigest = Digest("mopp");
        capture.materials32 = Array(0u);
        capture.materials16 = Array(0u);
        capture.materials8 = Array(0u);
        capture.transforms = Array(1u);
        capture.bigVertices = Array(0u);
        capture.bigTriangles = Array(0u);
        capture.chunks = Array(1u);
        capture.convexPieces = Array(0u);
        capture.transformValues.push_back(TransformSummary{});
        capture.chunkValues.push_back(ChunkSummary{ 0u, 0u });
        return capture;
    }

    CaptureRecord ReadyCapsuleCapture()
    {
        auto capture = ReadyCapture();
        capture.nativeRootShapeType = "hkpCapsuleShape";
        capture.nativeRootShapeVtableRva = 0x17A96B8u;
        capture.nativeRootShapeVtableMatch = "hkpCapsuleShape";
        capture.nativeRootShapeVtableAddressLibraryId = 227306u;
        capture.nativeRootShapeVtableTargets.clear();
        for (std::uint64_t index = 0u; index < 18u; ++index) {
            capture.nativeRootShapeVtableTargets.push_back(
                VtableTargetSummary{
                    0xB1E000u + index * 0x100u,
                    "module-executable" });
        }
        capture.nativeRootShapeRttiType = ".?AVhkpCapsuleShape@@";
        capture.nativeRootShapeRttiBases.front().typeName =
            ".?AVhkpCapsuleShape@@";
        capture.nativeRootShapeRuntimeType = 5u;
        capture.nativeCapsuleFieldsPresent = true;
        capture.nativeCapsuleRadiusBits = 0x3DCCCCCDu;
        capture.nativeCapsuleVertexABits = {
            0x3F800000u, 0x40000000u, 0x40400000u, 0u };
        capture.nativeCapsuleVertexBBits = {
            0x40800000u, 0x40A00000u, 0x40C00000u, 0u };
        capture.nativeCapsuleAabbsPresent = true;
        capture.nativeCapsuleIdentityAabbMinBits = {
            0x3F666666u, 0x3FF33333u, 0x4039999Au };
        capture.nativeCapsuleIdentityAabbMaxBits = {
            0x40833333u, 0x40A33333u, 0x40C33333u };
        capture.nativeCapsuleMotionAabbMinBits =
            capture.nativeCapsuleIdentityAabbMinBits;
        capture.nativeCapsuleMotionAabbMaxBits =
            capture.nativeCapsuleIdentityAabbMaxBits;
        capture.nativeCapsuleDistinguishingAabbPresent = true;
        capture.nativeCapsuleDistinguishingRotationBits =
            kCapsuleDistinguishingRotationBits;
        capture.nativeCapsuleDistinguishingTranslationBits =
            kCapsuleDistinguishingTranslationBits;
        capture.nativeCapsuleDistinguishingAabbMinBits = {
            0x42F00000u, 0xC2700000u, 0xBF800000u };
        capture.nativeCapsuleDistinguishingAabbMaxBits = {
            0x43000000u, 0xC2500000u, 0x3F800000u };
        capture.nativeCapsuleRaysPresent = true;
        capture.nativeCapsuleRayFromBits = kCapsuleRayFromBits;
        capture.nativeCapsuleRayToBits = kCapsuleRayToBits;
        capture.nativeCapsuleRayInitialFractionBits =
            kCapsuleRayInitialFractionBits;
        capture.nativeCapsuleRayHitBits = kCapsulePineRayHitBits;
        capture.nativeCapsuleRayNormalBits.fill(0x7FC00000u);
        for (const auto ray : { 0u, 2u, 3u, 5u, 6u }) {
            capture.nativeCapsuleRayNormalBits[ray * 3u] = 0x3F800000u;
            capture.nativeCapsuleRayNormalBits[ray * 3u + 1u] = 0u;
            capture.nativeCapsuleRayNormalBits[ray * 3u + 2u] = 0u;
        }
        capture.nativeCapsuleRayFractionBits = {
            0x3F000000u, 0x3F800000u, 0x3E800000u,
            0x3DCCCCCDu, 0x3F800000u, 0x3F000000u,
            0x3F000000u, 0x3E800000u, 0x3F800000u };
        capture.nativeCapsuleRayExtraInfoBits =
            kCapsulePine05RayExtraInfoBits;
        capture.nativeCapsuleRayShapeKeyBits.fill(0xFFFFFFFFu);
        capture.nativeCapsuleRayHierarchyKeyBits.fill(0xFFFFFFFFu);
        capture.nativeRootShapeCodeRanges.clear();
        capture.nativeRootShapeCodeRanges.push_back(CodeRangeSummary{
            "capsule-cast-ray",
            capture.nativeRootShapeVtableTargets[8].rva,
            capture.nativeRootShapeVtableTargets[8].rva,
            capture.nativeRootShapeVtableTargets[8].rva + 0x100u,
            0x100u,
            Digest("capsule-ray-code"),
            false,
        });
        capture.nativeWorldScaleBits = 0x428BF8E4u;
        capture.nativeWorldScaleInverseBits = 0x3C6A1909u;
        capture.moppType.clear();
        capture.compressedShapeType.clear();
        capture.moppChildPresent = false;
        capture.compressedWrapperPresent = false;
        capture.compressedDataPresent = false;
        capture.moppDataBytes = 0u;
        capture.moppDigest.clear();
        capture.materials32 = {};
        capture.materials16 = {};
        capture.materials8 = {};
        capture.transforms = {};
        capture.bigVertices = {};
        capture.bigTriangles = {};
        capture.chunks = {};
        capture.convexPieces = {};
        capture.transformValues.clear();
        capture.chunkValues.clear();
        return capture;
    }

    void TestPathContract()
    {
        const auto normalized = NormalizeModelPath(
            "Meshes\\Architecture/Test.NIF");
        Require(
            normalized.valid && normalized.normalized ==
                "meshes/architecture/test.nif",
            "relative mesh path canonicalizes deterministically");
        for (const auto& path : {
                 std::string{},
                 std::string("/meshes/test.nif"),
                 std::string("../meshes/test.nif"),
                 std::string("meshes/../test.nif"),
                 std::string("C:meshes/test.nif"),
                 std::string("meshes//test.nif"),
                 std::string("textures/test.dds") }) {
            Require(!NormalizeModelPath(path).valid, "unsafe path fails closed");
        }
        std::string control = "meshes/test.nif";
        control[3] = '\n';
        Require(
            !NormalizeModelPath(control).valid,
            "control byte in model path fails closed");
    }

    void TestShaAndCaptureAgreement()
    {
        Require(
            Sha256Hex(std::as_bytes(std::span<const char>("abc", 3u))) ==
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
            "SHA-256 digest is exact");

        auto first = ReadyCapture();
        const auto validation = ValidateCapture(first);
        Require(validation.valid, "bounded synthetic capture validates");
        const auto digest = SemanticDigest(first);
        Require(digest.size() == 64u, "semantic digest is strong and fixed width");
        const auto second = first;
        const auto third = first;
        Require(
            SemanticallyEqual(first, second) && SemanticallyEqual(first, third),
            "three identical normalized captures agree");
        auto changed = first;
        changed.collisionFlags ^= 1u;
        Require(
            !SemanticallyEqual(first, changed),
            "differing semantic field rejects run agreement");
        const auto json = ToJson(first);
        Require(
                json.find("collision-loader-capture") != std::string::npos &&
                json.find("\"schema\":" +
                    std::to_string(kCaptureSchemaVersion)) !=
                    std::string::npos &&
                json.find(digest) != std::string::npos &&
                json.find("diagnostic_digest") != std::string::npos,
            "capture JSON contains event and semantic digest");

        auto partial = first;
        partial.status = CaptureStatus::unsupportedType;
        Require(
            SemanticDigest(partial).empty() &&
                DiagnosticDigest(partial).size() == 64u,
            "incomplete capture retains only a diagnostic digest");

        const auto capsule = ReadyCapsuleCapture();
        Require(
            ValidateCapture(capsule).valid &&
                SemanticDigest(capsule).size() == 64u,
            "exact bounded native capsule capture validates");
        const auto capsuleJson = ToJson(capsule);
        Require(
                capsuleJson.find("\"schema\":" +
                    std::to_string(kCaptureSchemaVersion)) !=
                    std::string::npos &&
                capsuleJson.find("native_rigid_motion_quaternion0_bits") !=
                    std::string::npos &&
                capsuleJson.find("native_capsule_vertex_a_bits") !=
                    std::string::npos,
            "schema 19 emits exact native quaternion and capsule-ray fields");

        auto pine04 = capsule;
        pine04.modelPath = std::string(kCapsulePine04FixturePath);
        pine04.nativeCapsuleRayExtraInfoBits =
            kCapsulePine04RayExtraInfoBits;
        pine04.nativeRigidMotionRotationResetPresent = true;
        pine04.nativeRigidMotionIdentityResetRotationBits = {
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        pine04.nativeRigidMotionIdentityResetQuaternion0Bits = {
            0u, 0u, 0u, 0x3F800000u };
        pine04.nativeRigidMotionIdentityResetQuaternion1Bits =
            pine04.nativeRigidMotionIdentityResetQuaternion0Bits;
        pine04.nativeRigidMotionRestoredRotationBits =
            pine04.nativeRigidMotionRotationBits;
        pine04.nativeRigidMotionRestoredQuaternion0Bits =
            pine04.nativeRigidMotionQuaternion0Bits;
        pine04.nativeRigidMotionRestoredQuaternion1Bits =
            pine04.nativeRigidMotionQuaternion1Bits;
        pine04.nativeRigidMotionSetRotationTargetPresent = true;
        pine04.nativeRigidMotionSetRotationSlotRva = 0x4000u;
        pine04.nativeRigidMotionSetRotationResolvedRva = 0xBE65D0u;
        pine04.nativeRigidMotionSetRotationDirectJumpCount = 1u;
        pine04.nativeRigidMotionSetRotationDirectJumpRvas[0] = 0x4000u;
        pine04.nativeRigidMotionSetRotationQuaternionHelperPresent = true;
        pine04.nativeRigidMotionSetRotationQuaternionHelperRva = 0xA89B70u;
        pine04.nativeRigidMotionSetRotationQuaternionHelperCallRva = 0xBE65FEu;
        pine04.nativeRigidMotionSetRotationQuaternionHelperClosureCount = 1u;
        pine04.nativeRigidMotionSetRotationQuaternionHelperClosureRvas[0] =
            0xA89B70u;
        pine04.nativeRootShapeCodeRanges.push_back(CodeRangeSummary{
            "motion-set-rotation-adapter",
            0x4000u,
            0x4000u,
            0x4005u,
            5u,
            Digest("motion-set-rotation-adapter-code"),
            false,
        });
        pine04.nativeRootShapeCodeRanges.push_back(CodeRangeSummary{
            "motion-set-rotation",
            0xBE65D0u,
            0xBE65D0u,
            0xBE665Bu,
            0x8Bu,
            Digest("motion-set-rotation-code"),
            false,
        });
        pine04.nativeRootShapeCodeRanges.push_back(CodeRangeSummary{
            "motion-set-rotation-quaternion-helper",
            0xA89B70u,
            0xA89B70u,
            0xA89C07u,
            151u,
            Digest("motion-set-rotation-quaternion-helper-code"),
            false,
        });
        Require(
            ValidateCapture(pine04).valid,
            "pine04 exact local-ray fixture validates");
        auto experiment = pine04;
        experiment.nativeRigidMotionSetRotationExperimentPresent = true;
        experiment.nativeRigidMotionSetRotationExperimentObservationKind =
            "verified-set-rotation-output";
        experiment.nativeRigidMotionSetRotationExperimentSampleCount =
            static_cast<std::uint32_t>(kSetRotationExperimentSampleCount);
        experiment.nativeRigidMotionSetRotationRangeNonaliasPresent = true;
        experiment.nativeRigidMotionSetRotationRangeNonaliasObservationKind =
            std::string(kSetRotationRangeNonaliasObservationKind);
        experiment.nativeRigidMotionSetRotationRangeNonaliasSampleCount =
            static_cast<std::uint32_t>(kSetRotationExperimentSampleCount);
        experiment.nativeRigidMotionSetRotationRangeNonaliasSourceRangeBytes =
            static_cast<std::uint32_t>(kSetRotationSourceRangeBytes);
        experiment.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes =
            static_cast<std::uint32_t>(kSetRotationDestinationRangeBytes);
        experiment.nativeRigidMotionSetRotationRangeNonaliasPreAcceptedCount =
            static_cast<std::uint32_t>(kSetRotationExperimentSampleCount);
        experiment.nativeRigidMotionSetRotationRangeNonaliasPostAcceptedCount =
            static_cast<std::uint32_t>(kSetRotationExperimentSampleCount);
        experiment.nativeRigidMotionSetRotationExperimentInputQuaternionBits =
            kSetRotationExperimentInputQuaternionBits;
        experiment.nativeRigidMotionSetRotationExperimentOriginalMatrixBits = {
            0x3F800000u, 0u, 0u, 0u,
            0u, 0x3F800000u, 0u, 0u,
            0u, 0u, 0x3F800000u, 0u};
        experiment.nativeRigidMotionSetRotationExperimentRestoredMatrixBits =
            experiment.nativeRigidMotionSetRotationExperimentOriginalMatrixBits;
        for (std::size_t sample = 0u;
             sample < kSetRotationExperimentSampleCount;
             ++sample) {
            constexpr std::array<std::uint32_t, 12> kIdentityOutput{
                    0x3F800000u, 0u, 0u, 0u,
                    0u, 0x3F800000u, 0u, 0u,
                    0u, 0u, 0x3F800000u, 0u};
            std::copy(
                kIdentityOutput.begin(),
                kIdentityOutput.end(),
                experiment.nativeRigidMotionSetRotationExperimentOutputMatrixBits
                    .begin() + sample * kSetRotationExperimentMatrixLaneCount);
            std::copy(
                experiment.nativeRigidMotionTranslationBits.begin(),
                experiment.nativeRigidMotionTranslationBits.end(),
                experiment.nativeRigidMotionSetRotationExperimentOutputTranslationBits
                    .begin() + sample * 3u);
        }
        experiment.nativeRigidMotionSetRotationConstantOperandsPresent = true;
        experiment.nativeRigidMotionSetRotationConstantOperandsObservationKind =
            "verified-set-rotation-constant-operands";
        experiment.nativeRigidMotionSetRotationConstantOperandsSectionKind =
            "rdata-readonly-image";
        experiment.nativeRigidMotionSetRotationConstantOperandRvas =
            kSetRotationConstantOperandRvas;
        for (std::size_t operand = 0u;
             operand < kSetRotationConstantOperandCount;
             ++operand) {
            for (std::size_t word = 0u;
                 word < kSetRotationConstantOperandWordCount;
                 ++word) {
                experiment.nativeRigidMotionSetRotationConstantOperandBits[
                    operand * kSetRotationConstantOperandWordCount + word] =
                    0x3F800000u + static_cast<std::uint32_t>(operand * 0x10u + word);
            }
            const auto* words =
                experiment.nativeRigidMotionSetRotationConstantOperandBits.data() +
                operand * kSetRotationConstantOperandWordCount;
            experiment.nativeRigidMotionSetRotationConstantOperandDigests[operand] =
                Sha256Hex(std::as_bytes(std::span<const std::uint32_t>(
                    words, kSetRotationConstantOperandWordCount)));
        }
        experiment.nativeRigidMotionSetRotationMxcsrPresent = true;
        experiment.nativeRigidMotionSetRotationMxcsrObservationKind =
            "verified-set-rotation-mxcsr-owner-thread";
        experiment.nativeRigidMotionSetRotationMxcsrBoundaryPre.fill(0x1F80u);
        experiment.nativeRigidMotionSetRotationMxcsrBoundaryPost.fill(0x1F80u);
        experiment.nativeRigidMotionSetRotationMxcsrIdentityResetPre.fill(0x1F80u);
        experiment.nativeRigidMotionSetRotationMxcsrIdentityResetPost.fill(0x1F80u);
        experiment.nativeRigidMotionSetRotationMxcsrSamplePre.fill(0x1F80u);
        experiment.nativeRigidMotionSetRotationMxcsrSamplePost.fill(0x1F80u);
        Require(
            ValidateCapture(experiment).valid,
            "bounded SetRotation constant/MXCSR experiment validates");
        auto m00 = experiment;
        m00.modelPath = std::string(kCapsulePine05FixturePath);
        m00.nativeCapsuleRayExtraInfoBits = kCapsulePine05RayExtraInfoBits;
        m00.collisionOwnerWorldRotationBits =
            kControlledM00OwnerWorldRotationBits;
        m00.nativeRigidMotionSetRotationTraceDiscriminatorPresent = false;
        m00.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind.clear();
        m00.nativeRigidMotionSetRotationM00DiscriminatorPresent = true;
        m00.nativeRigidMotionSetRotationM00DiscriminatorObservationKind =
            std::string(kControlledM00ObservationKind);
        Require(
            ValidateCapture(m00).valid,
            "schema-24 m00 discriminator validates with complete experiment evidence");
        const auto m00Json = ToJson(m00);
        Require(
            m00Json.find("\"schema\":" +
                    std::to_string(kM00CaptureSchemaVersion)) !=
                std::string::npos &&
                m00Json.find(
                    "native_rigid_motion_set_rotation_m00_discriminator_present") !=
                    std::string::npos,
            "schema-24 emits the m00 discriminator marker");
        auto changedM00 = m00;
        changedM00.collisionOwnerWorldRotationBits[0] ^= 1u;
        Require(
            !ValidateCapture(changedM00).valid,
            "schema-24 m00 matrix identity is exact");
        auto m00OnTrace = m00;
        m00OnTrace.nativeRigidMotionSetRotationTraceDiscriminatorPresent = true;
        m00OnTrace.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind =
            "verified-trace-positive-owner-rotation";
        Require(
            !ValidateCapture(m00OnTrace).valid,
            "schema-24 rejects overlapping discriminator markers");
        const std::array<const std::array<std::uint32_t, 9>*, 3>
            branchMatrices{
                &kControlledBranchTriadM00OwnerWorldRotationBits,
                &kControlledBranchTriadM11OwnerWorldRotationBits,
                &kControlledBranchTriadM22OwnerWorldRotationBits,
            };
        const std::array<std::string_view, 3> branchNames{
            "m00", "m11", "m22"};
        for (std::size_t branchIndex = 0u;
             branchIndex < branchNames.size(); ++branchIndex) {
            auto branch = experiment;
            branch.modelPath = std::string(kCapsulePine05FixturePath);
            branch.nativeCapsuleRayExtraInfoBits =
                kCapsulePine05RayExtraInfoBits;
            branch.collisionOwnerWorldRotationBits = *branchMatrices[branchIndex];
            branch.nativeRigidMotionSetRotationTraceDiscriminatorPresent = false;
            branch.nativeRigidMotionSetRotationTraceDiscriminatorObservationKind.clear();
            branch.nativeRigidMotionSetRotationM00DiscriminatorPresent = false;
            branch.nativeRigidMotionSetRotationM00DiscriminatorObservationKind.clear();
            branch.nativeRigidMotionSetRotationBranchTriadPresent = true;
            branch.nativeRigidMotionSetRotationBranchTriadRole =
                "20260826-schema25-" + std::string(branchNames[branchIndex]) +
                "-run-01";
            branch.nativeRigidMotionSetRotationBranchTriadBranch =
                std::string(branchNames[branchIndex]);
            branch.nativeRigidMotionSetRotationBranchTriadObservationKind =
                "verified-schema25-largest-diagonal-" +
                std::string(branchNames[branchIndex]) + "-owner-rotation";
            branch.nativeRigidMotionSetRotationBranchTriadMatrixBits =
                *branchMatrices[branchIndex];
            Require(
                ValidateCapture(branch).valid,
                "schema-25 branch-triad evidence validates for every owner branch");
            const auto branchJson = ToJson(branch);
            Require(
                branchJson.find("\"schema\":" +
                        std::to_string(kBranchTriadCaptureSchemaVersion)) !=
                    std::string::npos &&
                    branchJson.find(
                        "native_rigid_motion_set_rotation_branch_triad_matrix_bits") !=
                        std::string::npos,
                "schema-25 emits branch marker and matrix evidence");
            auto changedBranch = branch;
            changedBranch.nativeRigidMotionSetRotationBranchTriadMatrixBits[0] ^= 1u;
            Require(
                !ValidateCapture(changedBranch).valid,
                "schema-25 rejects a changed branch matrix word");
        }
        auto control = ReadyCapsuleCapture();
        control.nativeRigidMotionSetRotationBranchTriadPresent = true;
        control.nativeRigidMotionSetRotationBranchTriadRole =
            "20260826-schema25-pine05-control-01";
        Require(
            ValidateCapture(control).valid,
            "schema-25 stock control validates with branch observations absent");
        auto controlWithObservation = control;
        controlWithObservation.nativeRigidMotionSetRotationBranchTriadBranch = "m00";
        Require(
            !ValidateCapture(controlWithObservation).valid,
            "schema-25 control rejects an experimental branch marker");
        experiment.nativeRigidMotionSetRotationAbiObserverPresent = true;
        experiment.nativeRigidMotionSetRotationAbiObserverObservationKind =
            "verified-set-rotation-helper-entry-exit";
        experiment.nativeRigidMotionSetRotationAbiObserverSampleCount =
            static_cast<std::uint32_t>(kSetRotationAbiObserverSampleCount);
        experiment.nativeRigidMotionSetRotationAbiObserverEntryAcceptedCount =
            static_cast<std::uint32_t>(kSetRotationAbiObserverSampleCount);
        experiment.nativeRigidMotionSetRotationAbiObserverPostAcceptedCount =
            static_cast<std::uint32_t>(kSetRotationAbiObserverSampleCount);
        experiment.nativeRigidMotionSetRotationAbiObserverReturnMismatchCount = 0u;
        experiment.nativeRigidMotionSetRotationAbiObserverReturnUnreadableCount = 0u;
        experiment.nativeRigidMotionSetRotationAbiObserverReentrantRejectCount = 0u;
        experiment.nativeRigidMotionSetRotationAbiObserverThreadRejectCount = 0u;
        experiment.nativeRigidMotionSetRotationAbiObserverOverflowRejectCount = 0u;
        experiment.nativeRigidMotionSetRotationAbiObserverEntrySiteRva =
            0xA89B70u;
        experiment.nativeRigidMotionSetRotationAbiObserverPostSiteRva =
            0xBE6603u;
        experiment.nativeRigidMotionSetRotationAbiObserverExpectedReturnRva =
            0xBE6603u;
        experiment.nativeRigidMotionSetRotationAbiObserverEntryRipRvas.fill(
            0xA89B70u);
        experiment.nativeRigidMotionSetRotationAbiObserverPostRipRvas.fill(
            0xBE6603u);
        experiment.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas.fill(
            0xBE6603u);
        Require(
            ValidateCapture(experiment).valid,
            "accepted SetRotation range evidence validates");
        auto missingRange = experiment;
        missingRange.nativeRigidMotionSetRotationRangeNonaliasPresent = false;
        Require(
            !ValidateCapture(missingRange).valid,
            "missing SetRotation range evidence fails closed");
        auto overlappingRange = experiment;
        overlappingRange.nativeRigidMotionSetRotationRangeNonaliasOverlapRejectCount =
            1u;
        Require(
            !ValidateCapture(overlappingRange).valid,
            "overlapping SetRotation range evidence fails closed");
        auto overflowingRange = experiment;
        overflowingRange.nativeRigidMotionSetRotationRangeNonaliasOverflowRejectCount =
            1u;
        Require(
            !ValidateCapture(overflowingRange).valid,
            "overflowing SetRotation range evidence fails closed");
        auto wrongRangeKind = experiment;
        wrongRangeKind.nativeRigidMotionSetRotationRangeNonaliasObservationKind =
            "guessed-address-nonalias";
        Require(
            !ValidateCapture(wrongRangeKind).valid,
            "wrong SetRotation range provenance fails closed");
        auto wrongRangeSize = experiment;
        wrongRangeSize.nativeRigidMotionSetRotationRangeNonaliasDestinationRangeBytes =
            16u;
        Require(
            !ValidateCapture(wrongRangeSize).valid,
            "wrong SetRotation destination range size fails closed");
        auto changedAbiReturn = experiment;
        changedAbiReturn.nativeRigidMotionSetRotationAbiObserverEntryReturnRvas[0] ^=
            1u;
        Require(
            !ValidateCapture(changedAbiReturn).valid,
            "changed ABI observer return identity fails closed");
        auto changedAbiRole = experiment;
        changedAbiRole.nativeRigidMotionSetRotationAbiObserverEntryGprRoles[0] =
            0x80u;
        Require(
            !ValidateCapture(changedAbiRole).valid,
            "unknown ABI observer GPR role fails closed");
        auto rejectedAbi = experiment;
        rejectedAbi.nativeRigidMotionSetRotationAbiObserverThreadRejectCount = 1u;
        Require(
            !ValidateCapture(rejectedAbi).valid,
            "observed ABI observer rejection fails closed");
        auto nonReadyAbi = experiment;
        nonReadyAbi.status = CaptureStatus::mutation;
        Require(
            !ValidateCapture(nonReadyAbi).valid,
            "non-ready ABI observer evidence fails closed");
        auto partialAbi = pine04;
        partialAbi.nativeRigidMotionSetRotationAbiObserverPresent = true;
        partialAbi.nativeRigidMotionSetRotationAbiObserverEntrySiteRva =
            0xA89B70u;
        Require(
            !ValidateCapture(partialAbi).valid,
            "partial ABI observer evidence fails closed");
        auto changedExperimentInput = experiment;
        changedExperimentInput
            .nativeRigidMotionSetRotationExperimentInputQuaternionBits[0] ^= 1u;
        Require(
            !ValidateCapture(changedExperimentInput).valid,
            "changed SetRotation experiment input fails closed");
        auto changedConstantRva = experiment;
        changedConstantRva.nativeRigidMotionSetRotationConstantOperandRvas[0] ^= 1u;
        Require(
            !ValidateCapture(changedConstantRva).valid,
            "changed SetRotation constant RVA fails closed");
        auto changedConstantWord = experiment;
        changedConstantWord.nativeRigidMotionSetRotationConstantOperandBits[0] ^= 1u;
        Require(
            !ValidateCapture(changedConstantWord).valid,
            "changed SetRotation constant word fails digest binding");
        auto changedMxcsr = experiment;
        changedMxcsr.nativeRigidMotionSetRotationMxcsrSamplePost[0] ^= 1u;
        Require(
            !ValidateCapture(changedMxcsr).valid,
            "changed SetRotation MXCSR fails closed");
        for (std::size_t lane =
                 6u * kSetRotationExperimentQuaternionLaneCount;
             lane < kSetRotationExperimentInputQuaternionBits.size();
             ++lane) {
            auto changedAddedInput = experiment;
            changedAddedInput
                .nativeRigidMotionSetRotationExperimentInputQuaternionBits[lane] ^=
                1u;
            Require(
                !ValidateCapture(changedAddedInput).valid,
                "every expanded SetRotation input lane is corpus-bound");
        }
        auto malformedExperimentOutput = experiment;
        malformedExperimentOutput
            .nativeRigidMotionSetRotationExperimentOutputMatrixBits[0] =
            0x7FC00000u;
        Require(
            !ValidateCapture(malformedExperimentOutput).valid,
            "nonfinite SetRotation experiment output fails closed");
        for (std::size_t lane = 6u * kSetRotationExperimentMatrixLaneCount;
             lane < experiment
                       .nativeRigidMotionSetRotationExperimentOutputMatrixBits
                       .size();
             ++lane) {
            auto changedAddedOutput = experiment;
            changedAddedOutput
                .nativeRigidMotionSetRotationExperimentOutputMatrixBits[lane] =
                0x7FC00000u;
            Require(
                !ValidateCapture(changedAddedOutput).valid,
                "every expanded SetRotation output lane is finite-bound");
        }
        for (std::size_t lane = 6u * 3u;
             lane < experiment
                       .nativeRigidMotionSetRotationExperimentOutputTranslationBits
                       .size();
             ++lane) {
            auto changedAddedTranslation = experiment;
            changedAddedTranslation
                .nativeRigidMotionSetRotationExperimentOutputTranslationBits[lane] ^=
                1u;
            Require(
                !ValidateCapture(changedAddedTranslation).valid,
                "every expanded SetRotation translation lane is invariant-bound");
        }
        for (std::size_t lane = 0u;
             lane < experiment
                       .nativeRigidMotionSetRotationExperimentOriginalMatrixBits
                       .size();
             ++lane) {
            auto changedOriginal = experiment;
            changedOriginal
                .nativeRigidMotionSetRotationExperimentOriginalMatrixBits[lane] =
                0x7FC00000u;
            Require(
                !ValidateCapture(changedOriginal).valid,
                "every original SetRotation matrix lane is finite-bound");
            auto changedRestored = experiment;
            changedRestored
                .nativeRigidMotionSetRotationExperimentRestoredMatrixBits[lane] =
                0x7FC00000u;
            Require(
                !ValidateCapture(changedRestored).valid,
                "every restored SetRotation matrix lane is finite-bound");
        }
        auto absentNonzeroExperiment = pine04;
        absentNonzeroExperiment
            .nativeRigidMotionSetRotationExperimentInputQuaternionBits[0] = 1u;
        Require(
            !ValidateCapture(absentNonzeroExperiment).valid,
            "absent nonzero SetRotation experiment fails closed");
        auto absentPartialExperiment = pine04;
        absentPartialExperiment
            .nativeRigidMotionSetRotationExperimentObservationKind =
            "verified-set-rotation-output";
        Require(
            !ValidateCapture(absentPartialExperiment).valid,
            "absent partial SetRotation experiment fails closed");
        auto otherFixtureExperiment = experiment;
        otherFixtureExperiment.modelPath = kCapsulePine05FixturePath;
        Require(
            !ValidateCapture(otherFixtureExperiment).valid,
            "SetRotation experiment on another fixture fails closed");
        auto wrongExperimentKind = experiment;
        wrongExperimentKind.nativeRigidMotionSetRotationExperimentObservationKind =
            "guessed-helper-abi";
        Require(
            !ValidateCapture(wrongExperimentKind).valid,
            "wrong SetRotation experiment provenance fails closed");
        auto wrongExperimentCount = experiment;
        ++wrongExperimentCount.nativeRigidMotionSetRotationExperimentSampleCount;
        Require(
            !ValidateCapture(wrongExperimentCount).valid,
            "wrong SetRotation experiment count fails closed");
        auto unstableExperimentTranslation = experiment;
        unstableExperimentTranslation
            .nativeRigidMotionSetRotationExperimentOutputTranslationBits[0] =
            0x3F800000u;
        Require(
            !ValidateCapture(unstableExperimentTranslation).valid,
            "unstable SetRotation experiment translation fails closed");
        auto unrecoveredExperiment = experiment;
        unrecoveredExperiment
            .nativeRigidMotionSetRotationExperimentRestoredMatrixBits[0] ^= 1u;
        Require(
            !ValidateCapture(unrecoveredExperiment).valid,
            "unrestored SetRotation experiment motion fails closed");
        Require(
            ToJson(pine04).find(
                "native_rigid_motion_rotation_reset_present") !=
                std::string::npos,
            "pine04 schema emits bounded rotation reset fields");
        Require(
            ToJson(experiment).find(
                "native_rigid_motion_set_rotation_range_nonalias_present") !=
                std::string::npos,
            "schema-22 emits bounded range evidence fields");
        auto missingRotationReset = pine04;
        missingRotationReset.nativeRigidMotionRotationResetPresent = false;
        Require(
            !ValidateCapture(missingRotationReset).valid,
            "pine04 missing rotation reset fails closed");
        auto missingSetRotationTarget = pine04;
        missingSetRotationTarget.nativeRigidMotionSetRotationTargetPresent =
            false;
        Require(
            !ValidateCapture(missingSetRotationTarget).valid,
            "pine04 missing SetRotation target fails closed");
        auto missingQuaternionHelper = pine04;
        missingQuaternionHelper.nativeRigidMotionSetRotationQuaternionHelperPresent =
            false;
        missingQuaternionHelper.nativeRigidMotionSetRotationQuaternionHelperRva =
            0u;
        missingQuaternionHelper.nativeRigidMotionSetRotationQuaternionHelperCallRva =
            0u;
        missingQuaternionHelper.nativeRigidMotionSetRotationQuaternionHelperClosureCount =
            0u;
        missingQuaternionHelper.nativeRigidMotionSetRotationQuaternionHelperClosureRvas.fill(
            0u);
        Require(
            !ValidateCapture(missingQuaternionHelper).valid,
            "pine04 missing quaternion helper fails closed");
        auto changedQuaternionCall = pine04;
        changedQuaternionCall.nativeRigidMotionSetRotationQuaternionHelperCallRva +=
            1u;
        Require(
            !ValidateCapture(changedQuaternionCall).valid,
            "changed quaternion helper call identity fails closed");
        auto changedQuaternionTarget = pine04;
        changedQuaternionTarget.nativeRigidMotionSetRotationQuaternionHelperRva +=
            1u;
        Require(
            !ValidateCapture(changedQuaternionTarget).valid,
            "changed quaternion helper target fails closed");
        auto changedSetRotationTarget = pine04;
        changedSetRotationTarget.nativeRigidMotionSetRotationResolvedRva =
            0xBE65D1u;
        Require(
            !ValidateCapture(changedSetRotationTarget).valid,
            "changed SetRotation target fails helper binding");
        auto changedSetRotationRange = pine04;
        changedSetRotationRange.nativeRootShapeCodeRanges[2].endRva++;
        changedSetRotationRange.nativeRootShapeCodeRanges[2].size++;
        Require(
            !ValidateCapture(changedSetRotationRange).valid,
            "changed SetRotation range fails helper binding");
        auto changedHelperRange = pine04;
        changedHelperRange.nativeRootShapeCodeRanges[3].endRva++;
        changedHelperRange.nativeRootShapeCodeRanges[3].size++;
        Require(
            !ValidateCapture(changedHelperRange).valid,
            "changed helper range fails closed");
        auto duplicateHelperClosure = pine04;
        duplicateHelperClosure.nativeRigidMotionSetRotationQuaternionHelperClosureCount =
            2u;
        duplicateHelperClosure.nativeRigidMotionSetRotationQuaternionHelperClosureRvas[1] =
            0xA89B70u;
        Require(
            !ValidateCapture(duplicateHelperClosure).valid,
            "duplicate helper closure target fails closed");
        auto missingSecondaryClosure = pine04;
        missingSecondaryClosure.nativeRigidMotionSetRotationQuaternionHelperClosureCount =
            2u;
        missingSecondaryClosure.nativeRigidMotionSetRotationQuaternionHelperClosureRvas[1] =
            0xA89C10u;
        Require(
            !ValidateCapture(missingSecondaryClosure).valid,
            "missing helper secondary range fails closed");
        auto wrongSecondaryClosureRole = missingSecondaryClosure;
        wrongSecondaryClosureRole.nativeRootShapeCodeRanges.push_back(
            CodeRangeSummary{
                "unexpected-helper-closure-role",
                0xA89C10u,
                0xA89C10u,
                0xA89C20u,
                16u,
                Digest("unexpected-helper-closure-code"),
                false,
            });
        Require(
            !ValidateCapture(wrongSecondaryClosureRole).valid,
            "wrong helper secondary range role fails closed");
        auto nonzeroHelperSuffix = pine04;
        nonzeroHelperSuffix.nativeRigidMotionSetRotationQuaternionHelperClosureRvas[1] =
            0xA89C10u;
        Require(
            !ValidateCapture(nonzeroHelperSuffix).valid,
            "nonzero helper closure suffix fails closed");
        auto excessiveJumpCount = pine04;
        excessiveJumpCount.nativeRigidMotionSetRotationDirectJumpCount =
            static_cast<std::uint32_t>(kMaximumDirectJumpHops + 1u);
        Require(
            !ValidateCapture(excessiveJumpCount).valid,
            "pine04 excessive SetRotation jump chain fails closed");
        auto unexpectedRotationReset = capsule;
        unexpectedRotationReset.nativeRigidMotionRotationResetPresent = true;
        unexpectedRotationReset.nativeRigidMotionIdentityResetRotationBits =
            pine04.nativeRigidMotionIdentityResetRotationBits;
        Require(
            !ValidateCapture(unexpectedRotationReset).valid,
            "non-pine04 rotation reset fails closed");

        auto translated = capsule;
        translated.modelPath = std::string(kCapsuleTranslatedFixturePath);
        translated.nativeCapsuleRayHitBits =
            kCapsuleTranslatedRayHitBits;
        translated.nativeCapsuleRayExtraInfoBits =
            kCapsuleTranslatedRayExtraInfoBits;
        translated.nativeCapsuleRayNormalBits.fill(0x7FC00000u);
        translated.nativeCapsuleRayFractionBits =
            kCapsuleRayInitialFractionBits;
        for (const auto ray : { 0u, 2u, 3u, 6u, 7u, 8u }) {
            translated.nativeCapsuleRayNormalBits[ray * 3u] = 0x3F800000u;
            translated.nativeCapsuleRayNormalBits[ray * 3u + 1u] = 0u;
            translated.nativeCapsuleRayNormalBits[ray * 3u + 2u] = 0u;
            translated.nativeCapsuleRayFractionBits[ray] = 0u;
        }
        Require(
            ValidateCapture(translated).valid,
            "translated DLC1 exact local-ray fixture validates");
        auto fish04 = capsule;
        fish04.modelPath = std::string(kCapsuleFish04FixturePath);
        fish04.nativeCapsuleRayHitBits = kCapsuleFish04RayHitBits;
        fish04.nativeCapsuleRayExtraInfoBits =
            kCapsuleFish04RayExtraInfoBits;
        fish04.nativeCapsuleRayNormalBits.fill(0x7FC00000u);
        fish04.nativeCapsuleRayFractionBits =
            kCapsuleRayInitialFractionBits;
        for (const auto ray : { 0u, 2u, 3u }) {
            fish04.nativeCapsuleRayNormalBits[ray * 3u] = 0x3F800000u;
            fish04.nativeCapsuleRayNormalBits[ray * 3u + 1u] = 0u;
            fish04.nativeCapsuleRayNormalBits[ray * 3u + 2u] = 0u;
            fish04.nativeCapsuleRayFractionBits[ray] = 0u;
        }
        Require(
            ValidateCapture(fish04).valid,
            "pond-fish exact local-ray fixture validates");
        auto kagrumez = capsule;
        kagrumez.modelPath = std::string(kCapsuleKagrumezFixturePath);
        kagrumez.nativeCapsuleRayHitBits = kCapsuleKagrumezRayHitBits;
        kagrumez.nativeCapsuleRayExtraInfoBits =
            kCapsuleKagrumezRayExtraInfoBits;
        kagrumez.nativeCapsuleRayNormalBits.fill(0x7FC00000u);
        kagrumez.nativeCapsuleRayFractionBits =
            kCapsuleRayInitialFractionBits;
        for (const auto ray : { 0u, 2u, 3u }) {
            kagrumez.nativeCapsuleRayNormalBits[ray * 3u] = 0x3F800000u;
            kagrumez.nativeCapsuleRayNormalBits[ray * 3u + 1u] = 0u;
            kagrumez.nativeCapsuleRayNormalBits[ray * 3u + 2u] = 0u;
            kagrumez.nativeCapsuleRayFractionBits[ray] = 0u;
        }
        Require(
            ValidateCapture(kagrumez).valid,
            "Kagrumez exact local-ray fixture validates");
        auto mismatchedFixture = translated;
        mismatchedFixture.modelPath = std::string(kCapsulePine05FixturePath);
        Require(
            !ValidateCapture(mismatchedFixture).valid,
            "fixture path and exact local-ray classes cannot disagree");
        auto unknownFixture = capsule;
        unknownFixture.modelPath = "meshes/synthetic/unknown-capsule.nif";
        Require(
            !ValidateCapture(unknownFixture).valid,
            "unknown capsule fixture fails closed");
    }

    void TestModuleRvaNormalization()
    {
        const auto valid = NormalizeModuleRva(
            0x10000000u,
            0x10010000u,
            0x10001234u);
        Require(
            valid.valid && valid.rva == 0x1234u,
            "module-relative RVA normalization is exact");

        for (const auto values : {
                 std::array<std::uintptr_t, 3>{ 0u, 0x100u, 0x10u },
                 std::array<std::uintptr_t, 3>{ 0x100u, 0x100u, 0x100u },
                 std::array<std::uintptr_t, 3>{ 0x100u, 0x200u, 0x200u },
                 std::array<std::uintptr_t, 3>{
                     UINTPTR_MAX - 1u, UINTPTR_MAX, UINTPTR_MAX } }) {
            Require(
                !NormalizeModuleRva(values[0], values[1], values[2]).valid,
                "invalid or out-of-module RVA fails closed");
        }

        const std::array<MoppVtableCandidate, 3> candidates{
            MoppVtableCandidate{ 0x1000u, "base", 227765u },
            MoppVtableCandidate{ 0x2000u, "scaled", 240701u },
            MoppVtableCandidate{ 0u, "invalid", 999999u },
        };
        const auto exact = MatchMoppVtableRva(0x2000u, candidates);
        Require(
            exact.kind == MoppVtableMatchKind::unique &&
                exact.matchCount == 1u && exact.name == "scaled" &&
                exact.addressLibraryId == 240701u,
            "known MOPP vtable identity matches exact RVA");
        Require(
            MatchMoppVtableRva(0x3000u, candidates).kind ==
                MoppVtableMatchKind::none,
            "unknown MOPP vtable RVA fails closed");
        Require(
            MatchMoppVtableRva(0u, candidates).kind ==
                MoppVtableMatchKind::none,
            "invalid zero MOPP vtable candidate is ignored");

        const std::array<MoppVtableCandidate, 2> duplicateCandidates{
            MoppVtableCandidate{ 0x2000u, "scaled", 240701u },
            MoppVtableCandidate{ 0x2000u, "alias", 240703u },
        };
        const auto ambiguous = MatchMoppVtableRva(
            0x2000u,
            duplicateCandidates);
        Require(
            ambiguous.kind == MoppVtableMatchKind::ambiguous &&
                ambiguous.matchCount == 2u && ambiguous.name.empty() &&
                ambiguous.addressLibraryId == 0u,
            "duplicate known MOPP vtable RVAs fail closed as ambiguous");

        const auto validHeaders = ValidateMsvcRttiHeaders(
            1u,
            0x1234u,
            0x1234u,
            0u);
        Require(validHeaders.valid, "valid MSVC x64 RTTI headers pass");
        for (const auto invalidHeaders : {
                 std::array<std::uint64_t, 4>{ 0u, 0x1234u, 0x1234u, 0u },
                 std::array<std::uint64_t, 4>{ 2u, 0x1234u, 0x1234u, 0u },
                 std::array<std::uint64_t, 4>{ 1u, 0x1235u, 0x1234u, 0u },
                 std::array<std::uint64_t, 4>{ 1u, 0x1234u, 0x100000000u, 0u },
                 std::array<std::uint64_t, 4>{ 1u, 0x1234u, 0x1234u, 1u },
             }) {
            Require(
                !ValidateMsvcRttiHeaders(
                    static_cast<std::uint32_t>(invalidHeaders[0]),
                    static_cast<std::uint32_t>(invalidHeaders[1]),
                    invalidHeaders[2],
                    static_cast<std::uint32_t>(invalidHeaders[3]))
                     .valid,
                "malformed MSVC x64 RTTI headers fail closed");
        }
        Require(
            IsTerminatedVtablePrefix(2u, true, 32u),
            "terminated bounded vtable prefix reports termination");
        Require(
            !IsTerminatedVtablePrefix(32u, false, 32u),
            "vtable prefix at capture cap is not complete");
        Require(
            !IsTerminatedVtablePrefix(2u, false, 32u),
            "unterminated vtable prefix is incomplete");
    }

    void TestMalformedCaptureContract()
    {
        auto missingRoot = ReadyCapture();
        missingRoot.rootPresent = false;
        Require(
            !ValidateCapture(missingRoot).valid,
            "missing root fails closed");

        auto attachedRoot = ReadyCapture();
        attachedRoot.rootParentNull = false;
        Require(
            !ValidateCapture(attachedRoot).valid,
            "attached root parent fails closed");
        attachedRoot = ReadyCapture();
        attachedRoot.rootUserDataNull = false;
        Require(
            !ValidateCapture(attachedRoot).valid,
            "root user data attachment fails closed");

        auto truncated = ReadyCapture();
        truncated.chunkValues.clear();
        Require(
            !ValidateCapture(truncated).valid,
            "truncated chunk capture fails closed");

        auto outOfRange = ReadyCapture();
        outOfRange.chunkValues[0].transformIndex = 2u;
        Require(
            !ValidateCapture(outOfRange).valid,
            "out-of-range transform index fails closed");

        auto badDigest = ReadyCapture();
        badDigest.moppDigest = "not-a-digest";
        Require(
            !ValidateCapture(badDigest).valid,
            "malformed MOPP digest fails closed");

        auto unbounded = ReadyCapture();
        unbounded.moppDataBytes =
            static_cast<std::uint32_t>(kMaximumMoppBytes + 1u);
        Require(
            !ValidateCapture(unbounded).valid,
            "unbounded MOPP capture fails closed");

        auto missingRigidVtable = ReadyCapture();
        missingRigidVtable.nativeRigidVtableMatched = false;
        Require(
            !ValidateCapture(missingRigidVtable).valid,
            "ready capture without native rigid vtable evidence fails closed");

        auto missingOwnerTransforms = ReadyCapture();
        missingOwnerTransforms.collisionOwnerTransformsPresent = false;
        Require(
            !ValidateCapture(missingOwnerTransforms).valid,
            "ready capture without collision-owner transforms fails closed");

        auto missingRigidMotion = ReadyCapture();
        missingRigidMotion.nativeRigidMotionTransformPresent = false;
        Require(
            !ValidateCapture(missingRigidMotion).valid,
            "ready capture without native rigid motion fails closed");

        auto missingRigidQuaternions = ReadyCapture();
        missingRigidQuaternions.nativeRigidMotionQuaternionsPresent = false;
        Require(
            !ValidateCapture(missingRigidQuaternions).valid,
            "ready capture without native rigid quaternions fails closed");

        auto malformedTransform = ReadyCapture();
        malformedTransform.collisionOwnerLocalScaleBits = 0u;
        Require(
            !ValidateCapture(malformedTransform).valid,
            "ready capture with zero owner scale fails closed");
        malformedTransform = ReadyCapture();
        malformedTransform.nativeRigidMotionRotationBits[0] = 0x7FC00000u;
        Require(
            !ValidateCapture(malformedTransform).valid,
            "ready capture with non-finite rigid motion fails closed");
        malformedTransform = ReadyCapture();
        malformedTransform.nativeRigidMotionQuaternion1Bits[3] = 0x7FC00000u;
        Require(
            !ValidateCapture(malformedTransform).valid,
            "ready capture with non-finite rigid quaternion fails closed");
        malformedTransform = ReadyCapture();
        malformedTransform.nativeRigidMotionQuaternion0Bits.fill(0u);
        Require(
            !ValidateCapture(malformedTransform).valid,
            "ready capture with zero rigid quaternion fails closed");

        auto missingIdentity = ReadyCapture();
        missingIdentity.nativeRootShapeVtableDigest.clear();
        Require(
            !ValidateCapture(missingIdentity).valid,
            "ready capture without shape identity fails closed");

        auto malformedBoundary = ReadyCapture();
        malformedBoundary.nativeRootShapeVtableMatch =
            "hkScaledMoppBvTreeShape";
        malformedBoundary.nativeRootShapeContainerOffset = 0x1001;
        Require(
            !ValidateCapture(malformedBoundary).valid,
            "ready capture with out-of-range scaled child offset fails closed");

        malformedBoundary = ReadyCapture();
        malformedBoundary.nativeRootShapeVtableMatch =
            "hkScaledMoppBvTreeShape";
        malformedBoundary.nativeRootShapeContainerVtableMatch = "unmatched";
        Require(
            !ValidateCapture(malformedBoundary).valid,
            "ready capture with wrong scaled container identity fails closed");

        malformedBoundary = ReadyCapture();
        malformedBoundary.nativeRootShapeVtableMatch =
            "hkScaledMoppBvTreeShape";
        malformedBoundary.nativeRootShapeChildVtableMatch = "unmatched";
        Require(
            !ValidateCapture(malformedBoundary).valid,
            "ready capture with wrong scaled child identity fails closed");

        malformedBoundary = ReadyCapture();
        malformedBoundary.nativeRootShapeVtableMatch =
            "hkScaledMoppBvTreeShape";
        malformedBoundary.nativeRootShapeChildUserDataVtableMatch = "unmatched";
        Require(
            !ValidateCapture(malformedBoundary).valid,
            "ready capture with wrong scaled wrapper identity fails closed");

        auto malformedTarget = ReadyCapture();
        malformedTarget.nativeRootShapeVtableTargets[0].rva = 0u;
        Require(
            !ValidateCapture(malformedTarget).valid,
            "ready capture with malformed vtable target fails closed");

        auto malformedCodeRange = ReadyCapture();
        malformedCodeRange.nativeRootShapeCodeRanges[0].endRva = 0x3011u;
        Require(
            !ValidateCapture(malformedCodeRange).valid,
            "capture with malformed loaded code range fails closed");
        malformedCodeRange = ReadyCapture();
        malformedCodeRange.nativeRootShapeCodeRanges[0].size =
            static_cast<std::uint32_t>(kMaximumCodeRangeBytes + 1u);
        Require(
            !ValidateCapture(malformedCodeRange).valid,
            "capture with overlarge loaded code range fails closed");
        malformedCodeRange = ReadyCapture();
        malformedCodeRange.nativeRootShapeCodeRanges.push_back(
            malformedCodeRange.nativeRootShapeCodeRanges.front());
        Require(
            !ValidateCapture(malformedCodeRange).valid,
            "capture with duplicate loaded code target fails closed");

        auto changedIdentity = ReadyCapture();
        changedIdentity.nativeRootShapeVtableRva += 1u;
        Require(
            !SemanticallyEqual(ReadyCapture(), changedIdentity),
            "differing native identity rejects run agreement");

        auto nonNullBodyUserData = ReadyCapture();
        nonNullBodyUserData.bodyUserDataNull = false;
        Require(
            ValidateCapture(nonNullBodyUserData).valid,
            "body user data remains diagnostic rather than attachment evidence");

        auto malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleRadiusBits = 0x7FC00000u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "non-finite native capsule fields fail closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.moppChildPresent = true;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "capsule capture cannot claim a MOPP child");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleAabbsPresent = false;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "capsule capture without native AABBs fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleIdentityAabbMinBits[0] = 0x7FC00000u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "non-finite native capsule AABB fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleMotionAabbMinBits[0] = 0x41000000u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "inverted native capsule AABB fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleDistinguishingAabbPresent = false;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "missing distinguishing native capsule AABB fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleDistinguishingRotationBits[0] ^= 1u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "changed distinguishing transform fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleRaysPresent = false;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "missing native capsule rays fail closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleRayFromBits[0] ^= 1u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "changed native capsule ray input fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleRayInitialFractionBits[7] = 0u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "changed native capsule ray initial fraction fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleRayFractionBits[1] = 0u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "miss ray with changed fraction fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeCapsuleRayExtraInfoBits[0] = 1u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "changed native capsule ray hit type fails closed");
        malformedCapsule = ReadyCapsuleCapture();
        malformedCapsule.nativeRootShapeCodeRanges[0].targetRva += 1u;
        Require(
            !ValidateCapture(malformedCapsule).valid,
            "capsule ray code target mismatch fails closed");
    }

    void TestCodeRangeContract()
    {
        Require(
            IsWholeRangeInSegment(0x1100u, 0x1200u, 0x1000u, 0x2000u),
            "range wholly inside one executable segment is accepted");
        Require(
            IsWholeRangeInSegment(0x1000u, 0x2000u, 0x1000u, 0x2000u),
            "range ending at the exclusive segment boundary is accepted");
        Require(
            !IsWholeRangeInSegment(0x1F00u, 0x2100u, 0x1000u, 0x2000u),
            "range crossing a segment boundary is rejected");
        Require(
            !IsWholeRangeInSegment(0x1800u, 0x2800u, 0x1000u, 0x1800u),
            "range crossing a gap is rejected");
        Require(
            !IsWholeRangeInSegment(0x2000u, 0x2000u, 0x1000u, 0x3000u),
            "empty range is rejected");
        Require(
            !IsWholeRangeInSegment(
                UINTPTR_MAX - 1u,
                UINTPTR_MAX,
                UINTPTR_MAX - 1u,
                UINTPTR_MAX - 1u),
            "overflow boundary with invalid segment is rejected");
        Require(
            IsAggregateWithinLimit(0u, kMaximumCodeAggregateBytes, kMaximumCodeAggregateBytes),
            "aggregate exactly at the cap is accepted");
        Require(
            !IsAggregateWithinLimit(
                kMaximumCodeAggregateBytes,
                1u,
                kMaximumCodeAggregateBytes),
            "aggregate addition beyond the cap is rejected");
        Require(
            !IsAggregateWithinLimit(
                kMaximumCodeAggregateBytes + 1u,
                0u,
                kMaximumCodeAggregateBytes),
            "already-over-cap aggregate is rejected without subtraction overflow");

        auto malformedCodeRange = ReadyCapture();
        malformedCodeRange.nativeRootShapeCodeRanges[0].rawDumpWritten = true;
        Require(
            !ValidateCapture(malformedCodeRange).valid,
            "capture claiming a raw code dump is rejected");
    }
}

int main()
{
    TestPathContract();
    TestCodeRangeContract();
    TestShaAndCaptureAgreement();
    TestModuleRvaNormalization();
    TestMalformedCaptureContract();
    std::cout << "All collision probe contract tests passed\n";
    return EXIT_SUCCESS;
}
