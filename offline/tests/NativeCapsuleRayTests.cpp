#include "ogc/NativeCapsuleRay.h"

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
        constexpr std::array<std::uint32_t, 9> from{
            0x00000000u, 0x40800000u, 0x00000000u,
            0x00000000u, 0x40800000u, 0x40800000u,
            0xC0800000u, 0x00000000u, 0x00000000u };
        constexpr std::array<std::uint32_t, 9> to{
            0x00000000u, 0xC0800000u, 0x00000000u,
            0x00000000u, 0xC0800000u, 0x40800000u,
            0x41F00000u, 0x00000000u, 0x00000000u };
        const std::size_t offset = ray * 3u;
        return {
            Vector({ vertexA[0], vertexA[1], vertexA[2] }),
            Vector({ vertexB[0], vertexB[1], vertexB[2] }),
            Float(radius),
            Vector({ from[offset], from[offset + 1u], from[offset + 2u] }),
            Vector({ to[offset], to[offset + 1u], to[offset + 2u] }),
            1.0F,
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
        constexpr std::array<std::uint32_t, 3> fractions{
            1055909940u, 1065353216u, 1034258989u };
        constexpr std::array<std::uint32_t, 9> normals{
            960322032u, 1065236076u, 3186726654u,
            2143289344u, 2143289344u, 2143289344u,
            3212525324u, 1042197160u, 3186069393u };
        constexpr std::array<NativeCapsuleRayHitType, 3> types{
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::capB };
        for (std::size_t ray = 0u; ray < 3u; ++ray) {
            const auto result = EvaluateNativeCapsuleRayCandidate(
                Input(a, b, 1050254979u, ray));
            RequireBits(
                result,
                ray != 1u,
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
        constexpr std::array<std::uint32_t, 3> fractions{
            1054567563u, 1065353216u, 1034237203u };
        constexpr std::array<std::uint32_t, 9> normals{
            3121811532u, 1065353213u, 3030930846u,
            2143289344u, 2143289344u, 2143289344u,
            3212836873u, 976215655u, 976211150u };
        constexpr std::array<NativeCapsuleRayHitType, 3> types{
            NativeCapsuleRayHitType::body,
            NativeCapsuleRayHitType::none,
            NativeCapsuleRayHitType::capB };
        for (std::size_t ray = 0u; ray < 3u; ++ray) {
            const auto result = EvaluateNativeCapsuleRayCandidate(
                Input(a, b, 1058164178u, ray));
            RequireBits(
                result,
                ray != 1u,
                types[ray],
                fractions[ray],
                { normals[ray * 3u], normals[ray * 3u + 1u],
                  normals[ray * 3u + 2u] },
                "pine04 exact native ray bits");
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
}

int main()
{
    try {
        TestPine05ExactOracleBits();
        TestPine04ExactOracleBits();
        TestValidation();
        std::cout << "All native capsule-ray candidate tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
