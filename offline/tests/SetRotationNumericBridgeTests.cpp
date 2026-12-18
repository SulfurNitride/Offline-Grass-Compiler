#include "ogc/SetRotationNumericBridge.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <type_traits>

namespace
{
    using Input = ogc::SetRotationNumericBridgeInput;
    using Result = ogc::SetRotationNumericBridgeResult;
    using Status = ogc::SetRotationNumericBridgeStatus;

    void Require(const bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    void RequireOutput(
        const Input& input,
        const std::array<std::uint32_t, 12>& expected,
        const char* message)
    {
        const Result result = ogc::EvaluateSetRotationNumericBridge(input);
        Require(result.status == Status::numericReady, message);
        Require(result.outputWords == expected, message);
    }

    void TestPublicParityVectors()
    {
        // Expected words were generated independently by the public Fraction
        // oracle, not by this integer implementation.  These vectors exercise
        // shuffles, scalar-lane preservation, sign-XOR, cancellation, and
        // carry/rounding boundaries.
        RequireOutput(
            Input{{0u, 0u, 0u, 0u}},
            {0x3F800000u, 0u, 0u, 0u, 0u, 0x3F800000u, 0u, 0u,
             0u, 0u, 0x3F800000u, 0u},
            "zero parity vector");
        RequireOutput(
            Input{{0x80000000u, 0u, 0x80000000u, 0u}},
            {0x3F800000u, 0x80000000u, 0u, 0u, 0u, 0x3F800000u,
             0x80000000u, 0u, 0u, 0u, 0x3F800000u, 0u},
            "signed-zero parity vector");
        RequireOutput(
            Input{{0x3F800000u, 0u, 0u, 0u}},
            {0x3F800000u, 0u, 0u, 0u, 0u, 0xBF800000u, 0u, 0u,
             0u, 0u, 0xBF800000u, 0u},
            "positive one parity vector");
        RequireOutput(
            Input{{0xBF800000u, 0x3F800000u, 0u, 0u}},
            {0xBF800000u, 0xC0000000u, 0x80000000u, 0u,
             0xC0000000u, 0xBF800000u, 0u, 0u, 0u, 0u,
             0xC0400000u, 0u},
            "negative and positive one parity vector");
        RequireOutput(
            Input{{0x3F000000u, 0x3E800000u, 0x3E000000u, 0x3D800000u}},
            {0x3F580000u, 0x3E880000u, 0x3DC00000u, 0u,
             0x3E700000u, 0x3EF00000u, 0x3E000000u, 0x3E200000u,
             0x3E200000u, 0u, 0x3EC00000u, 0u},
            "fraction parity vector");
        RequireOutput(
            Input{{0x3F7FFFFFu, 0xBF7FFFFFu, 0x3F000000u, 0xBF000000u}},
            {0xBFBFFFFEu, 0xC01FFFFFu, 0u, 0u, 0xBFBFFFFEu,
             0xBFBFFFFEu, 0xBFFFFFFFu, 0x3FFFFFFFu, 0x3FFFFFFFu,
             0u, 0xC03FFFFEu, 0u},
            "adjacent-to-one parity vector");
        RequireOutput(
            Input{{0x3EAAAAABu, 0xBEAAAAABu, 0x3E4CCCCDu, 0xBE4CCCCDu}},
            {0x3F32A190u, 0xBE9ABCE0u, 0u, 0u, 0xBE11A2B4u,
             0x3F32A190u, 0xBE888889u, 0x3E888889u, 0x3E888889u,
             0u, 0x3F0E38E4u, 0u},
            "mixed-sign parity vector");
        RequireOutput(
            Input{{0x00800000u, 0x00800000u, 0x00800000u, 0x00800000u}},
            {0x3F800000u, 0u, 0u, 0u, 0u, 0x3F800000u, 0u, 0u,
             0u, 0u, 0x3F800000u, 0u},
            "least-normal parity vector");
        RequireOutput(
            Input{{0x3F000000u, 0xBF000000u, 0x3F000000u, 0xBF000000u}},
            {0u, 0xBF800000u, 0u, 0u, 0u, 0u, 0xBF800000u,
             0x3F800000u, 0x3F800000u, 0u, 0u, 0u},
            "cancellation parity vector");
        RequireOutput(
            Input{{0x3DCCCCCDu, 0x3E4CCCCDu, 0xBE99999Au, 0x3F19999Au}},
            {0x3F3D70A4u, 0xBEA3D70Bu, 0xBE99999Au, 0xBE75C290u,
             0x3ECCCCCDu, 0x3F4CCCCDu, 0u, 0x3E3851ECu,
             0x3E3851ECu, 0xBE75C290u, 0x3F666667u, 0u},
            "deterministic mixed parity vector");
    }

    void TestRefusalsAndOwnership()
    {
        const auto nonfinite = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x7F800000u, 0u, 0u, 0u}});
        Require(nonfinite.status == Status::inputNonFinite, "nonfinite refusal");
        Require(
            nonfinite.outputWords == std::array<std::uint32_t, 12>{},
            "refused result does not expose output words");
        const auto subnormal = ogc::EvaluateSetRotationNumericBridge(
            Input{{1u, 0u, 0u, 0u}});
        Require(
            subnormal.status == Status::inputNonzeroSubnormal,
            "subnormal refusal");
        const auto outOfBox = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x40000001u, 0u, 0u, 0u}});
        Require(
            outOfBox.status == Status::inputComponentOutOfSupportedDomain,
            "component bound refusal");
        RequireOutput(
            Input{{0x40000000u, 0u, 0u, 0u}},
            {0x3F800000u, 0u, 0u, 0u, 0u, 0xC0E00000u, 0u, 0u,
             0u, 0u, 0xC0E00000u, 0u},
            "positive two parity vector");
        RequireOutput(
            Input{{0xC0000000u, 0x40000000u, 0u, 0u}},
            {0xC0E00000u, 0xC1000000u, 0x80000000u, 0u,
             0xC1000000u, 0xC0E00000u, 0u, 0u, 0u, 0u,
             0xC1700000u, 0u},
            "mixed signed two parity vector");
        const auto abovePositiveTwo = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x40000001u, 0u, 0u, 0u}});
        Require(
            abovePositiveTwo.status == Status::inputComponentOutOfSupportedDomain,
            "positive two next-word refusal");
        const auto aboveNegativeTwo = ogc::EvaluateSetRotationNumericBridge(
            Input{{0xC0000001u, 0u, 0u, 0u}});
        Require(
            aboveNegativeTwo.status == Status::inputComponentOutOfSupportedDomain,
            "negative two next-word refusal");
        const auto arithmeticSubnormal = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x00800000u, 0x00800000u, 0x00800000u, 0x00800000u}});
        Require(
            arithmeticSubnormal.status == Status::numericReady,
            "least normal is operationally accepted");
        const auto tinyProduct = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x1F800000u, 0u, 0u, 0u}});
        Require(
            tinyProduct.status == Status::intermediateNonzeroSubnormal,
            "nonzero subnormal intermediate refusal");
        const auto underflowToZero = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x00800000u, 0u, 0u, 0u}});
        Require(
            underflowToZero.status == Status::numericReady,
            "underflow to signed zero is allowed");

        static_assert(sizeof(Input::words) == 16);
        static_assert(sizeof(Result::outputWords) == 48);
        static_assert(std::is_standard_layout_v<Input>);
        static_assert(std::is_standard_layout_v<Result>);
        static_assert(noexcept(ogc::EvaluateSetRotationNumericBridge(Input{})));
        const Result first = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x3F000000u, 0u, 0u, 0u}});
        const Result second = ogc::EvaluateSetRotationNumericBridge(
            Input{{0x3F000000u, 0u, 0u, 0u}});
        Require(first.status == Status::numericReady, "owned first result");
        Require(second.status == Status::numericReady, "owned second result");
        Require(
            &first.outputWords != &second.outputWords,
            "separate returned output objects");
        Require(first.outputWords == second.outputWords, "deterministic rerun");
    }

    void TestBinary32ArithmeticPrimitives()
    {
        std::uint32_t output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Add(
                0x3F800000u, 0x3F800000u, output) == Status::numericReady &&
                output == 0x40000000u,
            "binary32 add uses exact nearest-even words");
        Require(
            ogc::EvaluateSetRotationBinary32Sub(
                0x3F800000u, 0x3F800000u, output) == Status::numericReady &&
                output == 0u,
            "binary32 subtraction cancellation is positive zero");
        Require(
            ogc::EvaluateSetRotationBinary32Add(
                0x80000000u, 0x80000000u, output) == Status::numericReady &&
                output == 0x80000000u,
            "binary32 addition preserves matching signed zero");
        Require(
            ogc::EvaluateSetRotationBinary32Mul(
                0x3F000000u, 0x3F000000u, output) == Status::numericReady &&
                output == 0x3E800000u,
            "binary32 multiply is exact for one-quarter");
        Require(
            ogc::EvaluateSetRotationBinary32Div(
                0x3F000000u, 0x40000000u, output) == Status::numericReady &&
                output == 0x3E800000u,
            "binary32 divide is exact for one-quarter");
        Require(
            ogc::EvaluateSetRotationBinary32Div(
                0x3F800000u, 0x40400000u, output) == Status::numericReady &&
                output == 0x3EAAAAABu,
            "binary32 divide rounds one-third to nearest-even");
        Require(
            ogc::EvaluateSetRotationBinary32Sqrt(
                0x40000000u, output) == Status::numericReady &&
                output == 0x3FB504F3u,
            "binary32 square root rounds two independently");
        Require(
            ogc::EvaluateSetRotationBinary32Sqrt(
                0x3F000000u, output) == Status::numericReady &&
                output == 0x3F3504F3u,
            "binary32 square root rounds one-half independently");
        Require(
            ogc::EvaluateSetRotationBinary32Sqrt(
                0x00800000u, output) == Status::numericReady &&
                output == 0x20000000u,
            "binary32 square root accepts least-normal result");
        Require(
            ogc::EvaluateSetRotationBinary32Sqrt(
                0x80000000u, output) == Status::numericReady &&
                output == 0x80000000u,
            "binary32 square root preserves negative zero");

        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Div(
                0x3F000000u, 0u, output) == Status::intermediateNonFinite &&
                output == 0u,
            "binary32 divide by zero refuses and clears output");
        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Sqrt(
                0xBF800000u, output) == Status::intermediateNonFinite &&
                output == 0u,
            "binary32 negative square root refuses and clears output");
        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Sqrt(
                1u, output) == Status::intermediateNonzeroSubnormal &&
                output == 0u,
            "binary32 subnormal square root refuses and clears output");
        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Div(
                1u, 0x3F800000u, output) ==
                Status::intermediateNonzeroSubnormal &&
                output == 0u,
            "binary32 subnormal division input refuses and clears output");
        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Add(
                0x7F7FFFFFu, 0x7F7FFFFFu, output) ==
                Status::arithmeticOverflow && output == 0u,
            "binary32 add overflow refuses and clears output");
        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Mul(
                0x7F7FFFFFu, 0x40000000u, output) ==
                Status::arithmeticOverflow && output == 0u,
            "binary32 multiply overflow refuses and clears output");
        output = 0xFFFFFFFFu;
        Require(
            ogc::EvaluateSetRotationBinary32Div(
                0x00800000u, 0x40000000u, output) ==
                Status::intermediateNonzeroSubnormal && output == 0u,
            "binary32 division subnormal result refuses and clears output");
        Require(
            ogc::EvaluateSetRotationBinary32Div(
                0x80000000u, 0x3F800000u, output) == Status::numericReady &&
                output == 0x80000000u,
            "binary32 division preserves signed zero");
    }

    void TestDeterministicRandomizedPublicCorpus()
    {
        struct VectorCase
        {
            Input input;
            std::array<std::uint32_t, 12> expected;
        };
        // A deterministic normal-finite corpus generated independently from
        // the public Fraction oracle.  Keeping these words in the test makes
        // operation-order or shuffle mutations observable without any native
        // or private evidence dependency.
        constexpr std::array<VectorCase, 4> cases{
            VectorCase{
                Input{{0xB3723369u, 0x3C25D583u, 0x3F2D30ADu, 0x327B7767u}},
                {0x3DACE763u, 0x32A0512Fu, 0xB3A47DB1u, 0x3C6061A3u,
                 0xB2B3EDD3u, 0x3DAD52D0u, 0x3C6061A3u, 0xB3A337E5u,
                 0xB3A337E5u, 0x3C6061A3u, 0x3F7FF292u, 0x00000000u}},
            VectorCase{
                Input{{0x33430031u, 0xBC54E58Bu, 0x3B41A5F5u, 0x3862C3EFu}},
                {0x3F7FE8B9u, 0x34AAE68Du, 0x35BC9ECEu, 0xB8A10B12u,
                 0xB4AC2AE3u, 0x3F7FFEDBu, 0xB8A10B10u, 0xB5BC8C5Eu,
                 0xB5BC8C5Eu, 0xB8A10B12u, 0x3F7FE9DEu, 0x00000000u}},
            VectorCase{
                Input{{0xBD3565F9u, 0xBA2DF693u, 0x3B6CC43Du, 0xBE7BA177u}},
                {0x3F7FFE3Bu, 0xBAE10573u, 0xBA2961C5u, 0xBCB25773u,
                 0x3AF06E07u, 0x3F7EFD37u, 0x3CB24357u, 0x36CE5B00u,
                 0x36CE5B00u, 0xBCB25773u, 0x3F7EFEDEu, 0x00000000u}},
            VectorCase{
                Input{{0xB97C84C1u, 0x3A71289Bu, 0xB503AB85u, 0xB2782FFFu}},
                {0x3F7FFFE4u, 0xB4EDE107u, 0x2F907DE8u, 0xB079FC55u,
                 0xB4EDE107u, 0x3F7FFFFEu, 0xB0762915u, 0x2F6688ACu,
                 0x2F6688ACu, 0xB079FC55u, 0x3F7FFFE2u, 0x00000000u}},
        };
        for (const VectorCase& item : cases) {
            RequireOutput(item.input, item.expected, "randomized parity vector");
        }
    }
}

int main()
{
    Require(
        ogc::kSetRotationNumericBridgeContract ==
            "set-rotation-numeric-bridge-f32-v2",
        "bridge contract identifier");
    Require(
        ogc::kSetRotationNumericBridgeNumericSpecSha256 ==
            "12a96df3bd6f87ac21aa922cad99f6d20609b3b33f3f9005b62dc7a6f3eb57aa",
        "numeric specification pin");
    Require(
        ogc::kSetRotationNumericBridgeCertificateSha256 ==
            "98fb98a414ffcca4b163bd473c1fc8fe8e2b885a81a1dbbeb69c05a127340eed",
        "numeric certificate pin");
    Require(
        static_cast<bool>(ogc::EvaluateSetRotationNumericBridge(
            Input{{0u, 0u, 0u, 0u}})),
        "numeric-ready status converts to true");
    TestPublicParityVectors();
    TestRefusalsAndOwnership();
    TestBinary32ArithmeticPrimitives();
    TestDeterministicRandomizedPublicCorpus();
    return 0;
}
