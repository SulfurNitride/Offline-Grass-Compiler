#include "CollisionProbeContract.h"

#include <array>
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
        capture.modelPath = "Meshes\\Synthetic\\Test.NIF";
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
        capture.collisionSceneObjectMatches = true;
        capture.bodyWorldNull = true;
        capture.bodyUserDataNull = true;
        capture.nativeRigidVtableMatched = true;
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
                json.find(digest) != std::string::npos &&
                json.find("diagnostic_digest") != std::string::npos,
            "capture JSON contains event and semantic digest");

        auto partial = first;
        partial.status = CaptureStatus::unsupportedType;
        Require(
            SemanticDigest(partial).empty() &&
                DiagnosticDigest(partial).size() == 64u,
            "incomplete capture retains only a diagnostic digest");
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

        auto nonNullBodyUserData = ReadyCapture();
        nonNullBodyUserData.bodyUserDataNull = false;
        Require(
            ValidateCapture(nonNullBodyUserData).valid,
            "body user data remains diagnostic rather than attachment evidence");
    }
}

int main()
{
    TestPathContract();
    TestShaAndCaptureAgreement();
    TestMalformedCaptureContract();
    std::cout << "All collision probe contract tests passed\n";
    return EXIT_SUCCESS;
}
