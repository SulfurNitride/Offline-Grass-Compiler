#include "ogc/NativeCapsuleRay.h"
#include "ogc/NativeCapsulePlacement.h"
#include "ogc/NativeOwnerRotationBridge.h"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{
    using namespace ogc;

    void Require(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    float Float(std::uint32_t bits)
    {
        return std::bit_cast<float>(bits);
    }

    std::array<float, 3> Vector(const std::array<std::uint32_t, 3>& bits)
    {
        return { Float(bits[0]), Float(bits[1]), Float(bits[2]) };
    }

    NativeCapsuleRayInput Input(
        const std::array<std::uint32_t, 4>& vertexA,
        const std::array<std::uint32_t, 4>& vertexB,
        std::uint32_t radius,
        std::size_t ray)
    {
        constexpr std::array<std::uint32_t, 27> from{
            0x00000000u, 0x40800000u, 0x00000000u,
            0x00000000u, 0x40800000u, 0x40800000u,
            0xC0800000u, 0x00000000u, 0x00000000u,
            0x41F00000u, 0x00000000u, 0x00000000u,
            0x00000000u, 0x00000000u, 0x00000000u,
            0x40800000u, 0x40800000u, 0x3E4CCCCDu,
            0x41F00000u, 0x3E800000u, 0x00000000u,
            0x00000000u, 0x40800000u, 0x00000000u,
            0x00000000u, 0x40800000u, 0x00000000u };
        constexpr std::array<std::uint32_t, 27> to{
            0x00000000u, 0xC0800000u, 0x00000000u,
            0x00000000u, 0xC0800000u, 0x40800000u,
            0x41F00000u, 0x00000000u, 0x00000000u,
            0xC0800000u, 0x00000000u, 0x00000000u,
            0x00000000u, 0x40800000u, 0x00000000u,
            0x40800000u, 0xC0800000u, 0xBE4CCCCDu,
            0xC0800000u, 0x3E800000u, 0x00000000u,
            0x00000000u, 0xC0800000u, 0x00000000u,
            0x00000000u, 0x3F333333u, 0x00000000u };
        constexpr std::array<std::uint32_t, 9> maximumFractions{
            0x3F800000u, 0x3F800000u, 0x3F800000u,
            0x3F800000u, 0x3F800000u, 0x3F800000u,
            0x3F800000u, 0x3E800000u, 0x3F800000u };
        const std::size_t offset = ray * 3u;
        return {
            Vector({ vertexA[0], vertexA[1], vertexA[2] }),
            Vector({ vertexB[0], vertexB[1], vertexB[2] }),
            Float(radius),
            Vector({ from[offset], from[offset + 1u], from[offset + 2u] }),
            Vector({ to[offset], to[offset + 1u], to[offset + 2u] }),
            Float(maximumFractions[ray]),
        };
    }

    void RequireBits(
        const NativeCapsuleRayResult& result,
        bool hit,
        NativeCapsuleRayHitType type,
        std::uint32_t fraction,
        const std::array<std::uint32_t, 3>& normal,
        const char* message)
    {
        Require(static_cast<bool>(result), message);
        Require(result.hit == hit, message);
        Require(result.hitType == type, message);
        Require(
            std::bit_cast<std::uint32_t>(result.fraction) == fraction,
            message);
        for (std::size_t axis = 0u; axis < 3u; ++axis) {
            Require(
                std::bit_cast<std::uint32_t>(result.normal[axis]) == normal[axis],
                message);
        }
    }

    void TestPine05ExactOracleBits()
    {
        constexpr std::array<std::uint32_t, 4> a{
            1099328140u, 3174984969u, 1031445187u, 1050254979u };
        constexpr std::array<std::uint32_t, 4> b{
            3212120737u, 3174984827u, 1024128047u, 1050254979u };
        constexpr std::array<std::uint32_t, 9> fractions{
            1055909940u, 1065353216u, 1034258989u,
            1052926178u, 1065353216u, 1055907014u,
            1060196210u, 1048576000u, 1065353216u };
        constexpr std::array<std::uint32_t, 27> normals{
            960322032u, 1065236076u, 3186726654u,
            2143289344u, 2143289344u, 2143289344u,
            3212525324u, 1042197160u, 3186069393u,
            1064793707u, 1042197279u, 3192967071u,
            2143289344u, 2143289344u, 2143289344u,
            958014893u, 1065275068u, 3183833281u,
            963863502u, 1065160797u, 3189417107u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u };
        constexpr std::array<NativeCapsuleRayHitType, 9> types{
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::capB,
            NativeCapsuleRayHitType::capA,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none };
        for (std::size_t ray = 0u; ray < types.size(); ++ray) {
            const auto result = EvaluateNativeCapsuleRayCandidate(
                Input(a, b, 1050254979u, ray));
            RequireBits(
                result,
                types[ray] != NativeCapsuleRayHitType::none,
                types[ray],
                fractions[ray],
                { normals[ray * 3u], normals[ray * 3u + 1u],
                  normals[ray * 3u + 2u] },
                "pine05 exact native ray bits");
        }
    }

    void TestPine04ExactOracleBits()
    {
        constexpr std::array<std::uint32_t, 4> a{
            1103987428u, 1013662563u, 1013659348u, 1058164178u };
        constexpr std::array<std::uint32_t, 4> b{
            3207565459u, 3116958874u, 3116953724u, 1058164178u };
        constexpr std::array<std::uint32_t, 9> fractions{
            1054567563u, 1065353216u, 1034237203u,
            1038173930u, 1065353216u, 1054560748u,
            1038373984u, 1048576000u, 1065353216u };
        constexpr std::array<std::uint32_t, 27> normals{
            3121811532u, 1065353213u, 3030930846u,
            2143289344u, 2143289344u, 2143289344u,
            3212836873u, 976215655u, 976211150u,
            1065342602u, 3167605859u, 3167603045u,
            2143289344u, 2143289344u, 2143289344u,
            3122293518u, 1065335274u, 1027431431u,
            1063854882u, 1054022545u, 3167603045u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u };
        constexpr std::array<NativeCapsuleRayHitType, 9> types{
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::capB,
            NativeCapsuleRayHitType::capA,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::capA,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none };
        for (std::size_t ray = 0u; ray < types.size(); ++ray) {
            const auto result = EvaluateNativeCapsuleRayCandidate(
                Input(a, b, 1058164178u, ray));
            RequireBits(
                result,
                types[ray] != NativeCapsuleRayHitType::none,
                types[ray],
                fractions[ray],
                { normals[ray * 3u], normals[ray * 3u + 1u],
                  normals[ray * 3u + 2u] },
                "pine04 exact native ray bits");
        }
    }

    void TestTranslatedDlc1BranchExactOracleBits()
    {
        constexpr std::array<std::uint32_t, 4> a{
            1047878406u, 1076447360u, 3217213655u, 1072759524u };
        constexpr std::array<std::uint32_t, 4> b{
            1047878406u, 3220903813u, 3217213650u, 1072759524u };
        constexpr std::array<std::uint32_t, 9> fractions{
            1024157852u, 1065353216u, 1035769024u,
            1062714027u, 1065353216u, 1065353216u,
            1062714027u, 1024157852u, 1034484457u };
        constexpr std::array<std::uint32_t, 27> normals{
            3187822246u, 1058222895u, 1062135289u,
            2143289344u, 2143289344u, 2143289344u,
            3205939969u, 0u, 1062135286u,
            1058456318u, 0u, 1062135287u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u,
            1058456318u, 864548319u, 1062135287u,
            3187822246u, 1058222895u, 1062135289u,
            3187822246u, 1058222896u, 1062135291u };
        constexpr std::array<NativeCapsuleRayHitType, 9> types{
            NativeCapsuleRayHitType::capA,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::capA,
            NativeCapsuleRayHitType::capA };
        for (std::size_t ray = 0u; ray < types.size(); ++ray) {
            const auto result = EvaluateNativeCapsuleRayCandidate(
                Input(a, b, 1072759524u, ray));
            RequireBits(
                result,
                types[ray] != NativeCapsuleRayHitType::none,
                types[ray],
                fractions[ray],
                { normals[ray * 3u], normals[ray * 3u + 1u],
                  normals[ray * 3u + 2u] },
                "translated DLC1 branch exact native ray bits");
        }
    }

    void TestKagrumezExactOracleBits()
    {
        constexpr std::array<std::uint32_t, 4> a{
            0u, 0u, 1016091370u, 1024226219u };
        constexpr std::array<std::uint32_t, 4> b{
            0u, 0u, 3174651203u, 1024226219u };
        constexpr std::array<std::uint32_t, 9> fractions{
            1056820785u, 1065353216u, 1039065133u,
            1063362505u, 1065353216u, 1065353216u,
            1065353216u, 1048576000u, 1065353216u };
        constexpr std::array<std::uint32_t, 27> normals{
            0u, 1065353216u, 854150536u,
            2143289344u, 2143289344u, 2143289344u,
            3212836864u, 0u, 854150482u,
            1065353216u, 0u, 854150164u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u,
            2143289344u, 2143289344u, 2143289344u };
        constexpr std::array<NativeCapsuleRayHitType, 9> types{
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::none };
        for (std::size_t ray = 0u; ray < types.size(); ++ray) {
            const auto result = EvaluateNativeCapsuleRayCandidate(
                Input(a, b, 1024226219u, ray));
            RequireBits(
                result,
                types[ray] != NativeCapsuleRayHitType::none,
                types[ray],
                fractions[ray],
                { normals[ray * 3u], normals[ray * 3u + 1u],
                  normals[ray * 3u + 2u] },
                "Kagrumez exact native ray bits");
        }
    }

    void TestValidation()
    {
        NativeCapsuleRayInput input{};
        input.vertexA = { -1.0F, 0.0F, 0.0F };
        input.vertexB = { 1.0F, 0.0F, 0.0F };
        input.radius = 0.5F;
        input.from = { 0.0F, 4.0F, 0.0F };
        input.to = { 0.0F, -4.0F, 0.0F };
        const auto result = EvaluateNativeCapsuleRayCandidate(input);
        Require(result && result.hit, "canonical capsule ray is accepted");
        Require(
            result.hitType == NativeCapsuleRayHitType::body,
            "canonical capsule ray selects the body");
        Require(
            result.hardwareReciprocalSquareRootUsed,
            "body result exposes the hardware reciprocal-square-root path");

        input.radius = 0.0F;
        Require(
            EvaluateNativeCapsuleRayCandidate(input).status ==
                NativeCapsuleRayStatus::invalidRadius,
            "zero radius fails closed");
        input.radius = 0.5F;
        input.from[0] = std::numeric_limits<float>::quiet_NaN();
        Require(
            EvaluateNativeCapsuleRayCandidate(input).status ==
                NativeCapsuleRayStatus::nonFiniteInput,
            "non-finite input fails closed");

        input.from[0] = 0.0F;
        input.maximumFraction = 0.0F;
        Require(
            EvaluateNativeCapsuleRayCandidate(input).status ==
                NativeCapsuleRayStatus::invalidFraction,
            "zero maximum fraction fails closed");
        input.maximumFraction = 1.0001F;
        Require(
            EvaluateNativeCapsuleRayCandidate(input).status ==
                NativeCapsuleRayStatus::invalidFraction,
            "maximum fraction above one fails closed");

        input.maximumFraction = 1.0F;
        input.from = { 0.0F, 0.0F, 0.0F };
        input.to = { 0.0F, -4.0F, 0.0F };
        const auto inside = EvaluateNativeCapsuleRayCandidate(input);
        Require(inside && !inside.hit, "ray starting inside reports no hit");
        Require(
            inside.hitType == NativeCapsuleRayHitType::none &&
                inside.fraction == 1.0F,
            "inside-start miss preserves result sentinels");
        Require(
            !inside.hardwareReciprocalSquareRootUsed,
            "inside-start rejection precedes reciprocal square root");
    }

    void TestBoundedMixedSourcePlacementCandidate()
    {
        Require(
            kNativeCapsulePlacementCandidateContract ==
                "ae-1.6.1170-capsule-owner-identity-positive-z-quarter-turn-or-trace-positive-public-matrix-serialized-rigid-translation-placement-candidate-v4",
            "capsule placement contract includes exact trace-positive seam");
        NativeCapsulePlacementInput input;
        input.vertexA = {
            Float(1047878406u), Float(1076447360u),
            Float(3217213655u), Float(1072759524u) };
        input.vertexB = {
            Float(1047878406u), Float(3220903813u),
            Float(3217213650u), Float(1072759524u) };
        input.radius = Float(1072759524u);
        input.serializedRigidTranslation = {
            Float(3210744330u), Float(3215748630u),
            Float(1062103388u), 0.0F };
        input.ownerWorldRotation = {
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        const auto result = EvaluateNativeCapsulePlacementCandidate(input);
        Require(
            static_cast<bool>(result),
            "translated DLC1 capsule placement is accepted");
        Require(
            result.vertexA == input.vertexA &&
                result.vertexB == input.vertexB &&
                std::bit_cast<std::uint32_t>(result.radius) == 1072759524u,
            "native capsule fields preserve serialized bits");
        constexpr std::array<std::uint32_t, 3> expectedTranslation{
            3210744330u, 3215748630u, 1062103388u };
        for (std::size_t axis = 0u; axis < expectedTranslation.size(); ++axis) {
            Require(
                std::bit_cast<std::uint32_t>(
                    result.rigidMotionTranslation[axis]) ==
                    expectedTranslation[axis],
                "serialized rigid translation matches native motion bits");
        }
        constexpr std::array<std::uint32_t, 9> expectedRotation{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        for (std::size_t component = 0u;
             component < expectedRotation.size(); ++component) {
            Require(
                std::bit_cast<std::uint32_t>(
                    result.rigidMotionRotation[component]) ==
                    expectedRotation[component],
                "identity owner rotation matches native identity bits");
        }

        NativeCapsulePlacementInput kagrumez;
        kagrumez.vertexA = {
            0.0F, 0.0F, Float(1016091370u), Float(1024226219u) };
        kagrumez.vertexB = {
            0.0F, 0.0F, Float(3174651203u), Float(1024226219u) };
        kagrumez.radius = Float(1024226219u);
        kagrumez.serializedRigidTranslation = {
            0.0F, Float(1085187745u), Float(1063677381u), 0.0F };
        kagrumez.ownerWorldRotation = input.ownerWorldRotation;
        const auto kagrumezResult =
            EvaluateNativeCapsulePlacementCandidate(kagrumez);
        Require(
            static_cast<bool>(kagrumezResult),
            "Kagrumez serialized rigid placement is accepted");
        Require(
            kagrumezResult.vertexA == kagrumez.vertexA &&
                kagrumezResult.vertexB == kagrumez.vertexB &&
                std::bit_cast<std::uint32_t>(kagrumezResult.radius) ==
                    std::bit_cast<std::uint32_t>(kagrumez.radius),
            "Kagrumez native capsule fields preserve serialized bits");
        for (std::size_t axis = 0u; axis < 3u; ++axis) {
            Require(
                std::bit_cast<std::uint32_t>(
                    kagrumezResult.rigidMotionTranslation[axis]) ==
                    std::bit_cast<std::uint32_t>(
                        kagrumez.serializedRigidTranslation[axis]),
                "Kagrumez serialized translation matches native motion bits");
        }
        for (std::size_t component = 0u;
             component < expectedRotation.size(); ++component) {
            Require(
                std::bit_cast<std::uint32_t>(
                    kagrumezResult.rigidMotionRotation[component]) ==
                    expectedRotation[component],
                "Kagrumez identity owner rotation matches native identity bits");
        }

        input.ownerWorldRotation = {
            0.0F, -1.0F, 0.0F,
            1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        const auto positiveZQuarterTurn =
            EvaluateNativeCapsulePlacementCandidate(input);
        Require(
            static_cast<bool>(positiveZQuarterTurn),
            "controlled positive-Z quarter-turn owner rotation is accepted");
        constexpr std::array<std::uint32_t, 9>
            expectedPositiveZQuarterTurnMotion{
                0x33800000u, 0x3F7FFFFFu, 0u,
                0xBF7FFFFFu, 0x33800000u, 0u,
                0u, 0u, 0x3F800000u };
        for (std::size_t component = 0u;
             component < expectedPositiveZQuarterTurnMotion.size();
             ++component) {
            Require(
                std::bit_cast<std::uint32_t>(
                    positiveZQuarterTurn.rigidMotionRotation[component]) ==
                    expectedPositiveZQuarterTurnMotion[component],
                "positive-Z quarter turn matches native motion bits");
        }
        Require(
            positiveZQuarterTurn.vertexA == input.vertexA &&
                positiveZQuarterTurn.vertexB == input.vertexB &&
                positiveZQuarterTurn.rigidMotionTranslation ==
                    std::array<float, 3>{
                        input.serializedRigidTranslation[0],
                        input.serializedRigidTranslation[1],
                        input.serializedRigidTranslation[2] },
            "quarter-turn placement preserves fields and rigid translation");

        input.ownerWorldRotation = {
            Float(0x3DCCF3BFu), Float(0xBF7EB702u), Float(0u),
            Float(0x3F7EB702u), Float(0x3DCCF3BFu), Float(0u),
            Float(0u), Float(0u), Float(0x3F800000u) };
        const auto tracePositivePlacement =
            EvaluateNativeCapsulePlacementCandidate(input);
        Require(
            static_cast<bool>(tracePositivePlacement),
            "trace-positive controlled owner rotation is accepted");
        const auto tracePositiveBridge = EvaluateNativeOwnerRotationBridge(
            NativeOwnerRotationBridgeInput{
                { 0x3DCCF3BFu, 0xBF7EB702u, 0u,
                  0x3F7EB702u, 0x3DCCF3BFu, 0u,
                  0u, 0u, 0x3F800000u } });
        Require(
            tracePositiveBridge.status ==
                NativeOwnerRotationBridgeStatus::numericReady,
            "trace-positive bridge remains numeric-ready for placement");
        for (std::size_t component = 0u;
             component < tracePositiveBridge.motionRotationWords.size();
             ++component) {
            Require(
                std::bit_cast<std::uint32_t>(
                    tracePositivePlacement.rigidMotionRotation[component]) ==
                    tracePositiveBridge.motionRotationWords[component],
                "trace-positive placement uses the owned bridge output");
        }

        input.ownerWorldRotation = {
            0.0F, 1.0F, 0.0F,
            -1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F };
        Require(
            EvaluateNativeCapsulePlacementCandidate(input).status ==
                NativeCapsulePlacementStatus::unsupportedOwnerRotation,
            "uncaptured negative-Z quarter turn fails closed");
        input.ownerWorldRotation = {
            1.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 1.0F };

        input.ownerWorldRotation[1] = 1.0F;
        Require(
            EvaluateNativeCapsulePlacementCandidate(input).status ==
                NativeCapsulePlacementStatus::unsupportedOwnerRotation,
            "nonidentity owner rotation fails closed");
        input.ownerWorldRotation[1] = 0.0F;
        input.ownerWorldRotation[0] = 0.0F;
        Require(
            EvaluateNativeCapsulePlacementCandidate(input).status ==
                NativeCapsulePlacementStatus::unsupportedOwnerRotation,
            "zero owner diagonal fails closed");
        input.ownerWorldRotation[0] = 1.0F;
        input.ownerWorldRotation[1] = Float(0x80000000u);
        Require(
            EvaluateNativeCapsulePlacementCandidate(input).status ==
                NativeCapsulePlacementStatus::unsupportedOwnerRotation,
            "negative-zero owner component fails closed");
        input.ownerWorldRotation[1] = 0.0F;
        input.ownerWorldRotation[4] =
            std::numeric_limits<float>::quiet_NaN();
        Require(
            EvaluateNativeCapsulePlacementCandidate(input).status ==
                NativeCapsulePlacementStatus::nonFiniteInput,
            "non-finite owner rotation fails closed");
        input.ownerWorldRotation[4] = 1.0F;
        input.serializedRigidTranslation[0] =
            std::numeric_limits<float>::infinity();
        Require(
            EvaluateNativeCapsulePlacementCandidate(input).status ==
                NativeCapsulePlacementStatus::nonFiniteInput,
            "non-finite serialized rigid translation fails closed");
    }

    void TestBoundedOwnerRotationBridge()
    {
        Require(
            kNativeOwnerRotationBridgeContract ==
                "native-owner-rotation-to-set-rotation-bridge-v2",
            "owner bridge contract identifier");
        constexpr std::array<std::uint32_t, 9> identityOwner{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        constexpr std::array<std::uint32_t, 4> identityQuaternion{
            0u, 0u, 0u, 0x3F800000u };
        constexpr std::array<std::uint32_t, 12> identityBridgeOutput{
            0x3F800000u, 0u, 0u, 0u,
            0u, 0x3F800000u, 0u, 0u,
            0u, 0u, 0x3F800000u, 0u };
        constexpr std::array<std::uint32_t, 9> identityMotion{
            0x3F800000u, 0u, 0u,
            0u, 0x3F800000u, 0u,
            0u, 0u, 0x3F800000u };
        const auto identity = EvaluateNativeOwnerRotationBridge(
            NativeOwnerRotationBridgeInput{ identityOwner });
        Require(
            identity.status == NativeOwnerRotationBridgeStatus::numericReady,
            "identity owner bridge is numeric-ready");
        Require(
            identity.bridgeStatus ==
                SetRotationNumericBridgeStatus::numericReady,
            "identity owner bridge reports numeric-ready arithmetic");
        Require(
            identity.sourceQuaternionWords == identityQuaternion,
            "identity owner bridge names the exact XYZW quaternion");
        Require(
            identity.motionRotationWords == identityMotion,
            "identity owner bridge extracts the three padded columns");
        const auto identityArithmetic = EvaluateSetRotationNumericBridge(
            SetRotationNumericBridgeInput{ identityQuaternion });
        Require(
            identityArithmetic.outputWords == identityBridgeOutput,
            "identity bridge padding is exact positive zero");

        constexpr std::array<std::uint32_t, 9> positiveZOwner{
            0u, 0xBF800000u, 0u,
            0x3F800000u, 0u, 0u,
            0u, 0u, 0x3F800000u };
        constexpr std::array<std::uint32_t, 4> positiveZQuaternion{
            0u, 0u, 0x3F3504F3u, 0x3F3504F3u };
        constexpr std::array<std::uint32_t, 12> positiveZBridgeOutput{
            0x33800000u, 0x3F7FFFFFu, 0u, 0u,
            0xBF7FFFFFu, 0x33800000u, 0u, 0u,
            0u, 0u, 0x3F800000u, 0u };
        constexpr std::array<std::uint32_t, 9> positiveZMotion{
            0x33800000u, 0x3F7FFFFFu, 0u,
            0xBF7FFFFFu, 0x33800000u, 0u,
            0u, 0u, 0x3F800000u };
        const auto positiveZ = EvaluateNativeOwnerRotationBridge(
            NativeOwnerRotationBridgeInput{ positiveZOwner });
        Require(
            positiveZ.status == NativeOwnerRotationBridgeStatus::numericReady,
            "positive-Z owner bridge is numeric-ready");
        Require(
            positiveZ.sourceQuaternionWords == positiveZQuaternion,
            "positive-Z owner bridge names the exact XYZW quaternion");
        Require(
            positiveZ.motionRotationWords == positiveZMotion,
            "positive-Z owner bridge preserves the observed motion bits");
        const auto positiveZArithmetic = EvaluateSetRotationNumericBridge(
            SetRotationNumericBridgeInput{ positiveZQuaternion });
        Require(
            positiveZArithmetic.outputWords == positiveZBridgeOutput,
            "positive-Z bridge padding is exact positive zero");

        constexpr std::array<std::uint32_t, 9> tracePositiveOwner{
            0x3DCCF3BFu, 0xBF7EB702u, 0u,
            0x3F7EB702u, 0x3DCCF3BFu, 0u,
            0u, 0u, 0x3F800000u };
        const auto tracePositive = EvaluateNativeOwnerRotationBridge(
            NativeOwnerRotationBridgeInput{ tracePositiveOwner });
        Require(
            tracePositive.status ==
                NativeOwnerRotationBridgeStatus::numericReady,
            "trace-positive controlled owner bridge is numeric-ready");
        Require(
            tracePositive.bridgeStatus ==
                SetRotationNumericBridgeStatus::numericReady,
            "trace-positive controlled arithmetic is numeric-ready");
        Require(
            tracePositive.sourceQuaternionWords !=
                std::array<std::uint32_t, 4>{},
            "trace-positive controlled bridge derives a quaternion");
        const auto tracePositiveArithmetic =
            EvaluateSetRotationNumericBridge(
                SetRotationNumericBridgeInput{
                    tracePositive.sourceQuaternionWords });
        Require(
            tracePositiveArithmetic.status ==
                SetRotationNumericBridgeStatus::numericReady,
            "trace-positive owned bridge output is numeric-ready");
        constexpr std::array<std::size_t, 9> kMotionWordIndices{
            0u, 1u, 2u, 4u, 5u, 6u, 8u, 9u, 10u };
        for (std::size_t index = 0u; index < kMotionWordIndices.size(); ++index) {
            Require(
                tracePositive.motionRotationWords[index] ==
                    tracePositiveArithmetic.outputWords[
                        kMotionWordIndices[index]],
                "trace-positive bridge extracts its padded columns");
        }
        Require(
            tracePositiveArithmetic.outputWords[3u] == 0u &&
                tracePositiveArithmetic.outputWords[7u] == 0u &&
                tracePositiveArithmetic.outputWords[11u] == 0u,
            "trace-positive bridge padding remains positive zero");
        const auto requireRefused = [](const std::array<std::uint32_t, 9>& bits,
                                       const char* message) {
            const auto result = EvaluateNativeOwnerRotationBridge(
                NativeOwnerRotationBridgeInput{ bits });
            Require(
                result.status ==
                    NativeOwnerRotationBridgeStatus::unsupportedOwnerRotation,
                message);
            Require(
                result.sourceQuaternionWords ==
                        std::array<std::uint32_t, 4>{} &&
                    result.motionRotationWords ==
                        std::array<std::uint32_t, 9>{} &&
                    result.bridgeStatus ==
                        SetRotationNumericBridgeStatus::inputWordInvalid,
                message);
        };
        for (std::size_t index = 0u; index < tracePositiveOwner.size(); ++index) {
            for (std::uint32_t bit = 0u; bit < 32u; ++bit) {
                auto mutated = tracePositiveOwner;
                mutated[index] ^= std::uint32_t{1u} << bit;
                requireRefused(
                    mutated,
                    "trace-positive one-bit mutation fails closed");
            }
        }
        for (std::size_t index = 0u; index < identityOwner.size(); ++index) {
            auto mutated = identityOwner;
            mutated[index] ^= 1u;
            requireRefused(mutated, "identity one-bit mutation fails closed");
        }
        for (std::size_t index = 0u; index < positiveZOwner.size(); ++index) {
            auto mutated = positiveZOwner;
            mutated[index] ^= 1u;
            requireRefused(
                mutated, "positive-Z one-bit mutation fails closed");
        }
        auto negativeZero = identityOwner;
        negativeZero[1] = 0x80000000u;
        requireRefused(
            negativeZero, "negative zero in a nominal-zero owner lane refuses");
        requireRefused(
            { 0u, 0x3F800000u, 0u,
              0xBF800000u, 0u, 0u,
              0u, 0u, 0x3F800000u },
            "negative-Z quarter turn fails closed");
        requireRefused(
            { 0x3F800000u, 0x3E800000u, 0u,
              0u, 0x3F800000u, 0u,
              0u, 0u, 0x3F800000u },
            "arbitrary finite owner matrix fails closed");
        requireRefused(
            { 0x3DCCF3BFu, 0x3F7EB702u, 0u,
              0xBF7EB702u, 0x3DCCF3BFu, 0u,
              0u, 0u, 0x3F800000u },
            "transposed trace-positive owner matrix fails closed");
        auto nonFinite = identityOwner;
        nonFinite[4] = 0x7F800000u;
        requireRefused(nonFinite, "non-finite owner matrix fails closed");
    }
}

int main()
{
    try {
        TestPine05ExactOracleBits();
        TestPine04ExactOracleBits();
        TestTranslatedDlc1BranchExactOracleBits();
        TestKagrumezExactOracleBits();
        TestValidation();
        TestBoundedOwnerRotationBridge();
        TestBoundedMixedSourcePlacementCandidate();
        std::cout << "All native capsule-ray candidate tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
