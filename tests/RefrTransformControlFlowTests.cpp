#include "RefrTransformControlFlow.h"
#include "RefrTransformLeafRange.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <initializer_list>
#include <limits>
#include <span>
#include <vector>

using grass_oracle::refr_control_flow::FailureReason;
using grass_oracle::refr_control_flow::Scan;
using grass_oracle::refr_control_flow::kMaximumFunctionBytes;
using grass_oracle::refr_control_flow::kMaximumDirectCalls;
using grass_oracle::refr_control_flow::kMaximumDirectTailJumps;
using grass_oracle::refr_control_flow::kMaximumInstructions;
using grass_oracle::refr_control_flow::AddSignedAddress;
using grass_oracle::refr_control_flow::DecodeEntryJump;
using grass_oracle::refr_control_flow::EntryJumpKind;
using grass_oracle::refr_leaf_range::Candidate;
using grass_oracle::refr_leaf_range::FindSpec;
using grass_oracle::refr_leaf_range::Spec;
using grass_oracle::refr_leaf_range::SupportedSpecs;
using grass_oracle::refr_leaf_range::Validate;
using grass_oracle::refr_leaf_range::kMaximumEnvelopeBytes;
using LeafFailureReason = grass_oracle::refr_leaf_range::FailureReason;

namespace
{
    int failures = 0;

    void Check(bool condition, const char* expression, int line)
    {
        if (!condition) {
            std::cerr << "FAIL line " << line << ": " << expression << '\n';
            ++failures;
        }
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    std::vector<std::byte> Bytes(std::initializer_list<std::uint8_t> values)
    {
        std::vector<std::byte> result;
        result.reserve(values.size());
        for (const auto value : values) {
            result.push_back(static_cast<std::byte>(value));
        }
        return result;
    }

    Candidate ValidLeafCandidate(const Spec& spec)
    {
        constexpr std::uintptr_t moduleBase = 0x10000000u;
        return Candidate{
            moduleBase + spec.expectedStartRva,
            moduleBase + spec.expectedStartRva,
            moduleBase + spec.expectedEndRva,
            moduleBase,
            moduleBase + 0x20000000u,
            true,
            true,
            false };
    }

    void LeafRangeFallbackContract()
    {
        const auto specs = SupportedSpecs();
        CHECK(specs.size() == 2u);
        const auto first = FindSpec(24374u, 24375u);
        const auto second = FindSpec(109629u, 109630u);
        CHECK(first.has_value());
        CHECK(second.has_value());
        CHECK(first->expectedStartRva == 0x3A8DF0u);
        CHECK(first->expectedEndRva == 0x3A8E10u);
        CHECK(second->expectedStartRva == 0x153B7A0u);
        CHECK(second->expectedEndRva == 0x153B7F8u);
        CHECK(!FindSpec(24374u, 24376u).has_value());
        CHECK(!FindSpec(24375u, 24374u).has_value());

        CHECK(Validate(*first, ValidLeafCandidate(*first)).accepted);
        CHECK(Validate(*second, ValidLeafCandidate(*second)).accepted);

        auto targetMismatch = ValidLeafCandidate(*first);
        ++targetMismatch.targetAddress;
        CHECK(Validate(*first, targetMismatch).reason ==
            LeafFailureReason::target_mismatch);

        auto startMismatch = ValidLeafCandidate(*first);
        ++startMismatch.resolvedStart;
        startMismatch.targetAddress = startMismatch.resolvedStart;
        CHECK(Validate(*first, startMismatch).reason ==
            LeafFailureReason::start_rva_mismatch);

        auto endMismatch = ValidLeafCandidate(*first);
        ++endMismatch.resolvedEnd;
        CHECK(Validate(*first, endMismatch).reason ==
            LeafFailureReason::end_rva_mismatch);

        const Spec invalidOrder{ 1u, 2u, 0x100u, 0x100u };
        auto invalidOrderCandidate = ValidLeafCandidate(invalidOrder);
        CHECK(Validate(invalidOrder, invalidOrderCandidate).reason ==
            LeafFailureReason::invalid_order);

        const Spec oversized{
            1u,
            2u,
            0u,
            static_cast<std::uint64_t>(kMaximumEnvelopeBytes) + 1u };
        auto oversizedCandidate = ValidLeafCandidate(oversized);
        CHECK(Validate(oversized, oversizedCandidate).reason ==
            LeafFailureReason::range_capped);

        auto outside = ValidLeafCandidate(*first);
        outside.moduleEnd = outside.resolvedEnd - 1u;
        CHECK(Validate(*first, outside).reason ==
            LeafFailureReason::outside_module);

        auto invalidModule = ValidLeafCandidate(*first);
        invalidModule.moduleBase = 0u;
        CHECK(Validate(*first, invalidModule).reason ==
            LeafFailureReason::invalid_module);

        auto unreadable = ValidLeafCandidate(*first);
        unreadable.readable = false;
        CHECK(Validate(*first, unreadable).reason ==
            LeafFailureReason::unreadable);

        auto nonExecutable = ValidLeafCandidate(*first);
        nonExecutable.executable = false;
        CHECK(Validate(*first, nonExecutable).reason ==
            LeafFailureReason::non_executable);

        auto overlapping = ValidLeafCandidate(*first);
        overlapping.unwindOverlap = true;
        CHECK(Validate(*first, overlapping).reason ==
            LeafFailureReason::unwind_overlap);

        const auto escaping = Scan(Bytes({ 0x75, 0x20, 0xC3 }));
        CHECK(!escaping.complete);
        CHECK(escaping.reason == FailureReason::branch_out_of_range);
        const auto failing = Scan(Bytes({ 0x0F }));
        CHECK(!failing.complete);
        CHECK(failing.truncated);
        CHECK(failing.reason == FailureReason::decode_failed);
    }

    void StraightLineAndConcreteShortJump()
    {
        const auto straight = Bytes({ 0x90, 0xC3 });
        const auto straightResult = Scan(straight);
        CHECK(straightResult.complete);
        CHECK(!straightResult.unsafe);

        // This is the observed legitimate EB 0A shape. Bytes skipped by the
        // jump are deliberately opcode-like and must not be decoded.
        const auto observed = Bytes({
            0xEB, 0x0A, 0xFF, 0xD0, 0xE9, 0x00, 0x00, 0x00,
            0x00, 0x0F, 0x05, 0xCC, 0xC3 });
        const auto observedResult = Scan(observed);
        CHECK(observedResult.complete);
        CHECK(observedResult.directCalls.empty());
    }

    void ForwardBackwardAndConditionalBranches()
    {
        const auto forward = Bytes({ 0xEB, 0x01, 0x90, 0xC3 });
        CHECK(Scan(forward).complete);

        // NOP; JMP -3 back to the NOP. The reachable loop is finite to
        // analyze even though it has no terminal return path.
        const auto backward = Bytes({ 0x90, 0xEB, 0xFD, 0xC3 });
        CHECK(Scan(backward).complete);

        // JNZ reaches the return on one path and falls through a NOP to it on
        // the other path.
        const auto conditional = Bytes({ 0x75, 0x01, 0x90, 0xC3 });
        CHECK(Scan(conditional).complete);
    }

    void DirectCallsAreReturnedAtBoundaries()
    {
        const auto external = Bytes({ 0xE8, 0x7F, 0x00, 0x00, 0x00, 0xC3 });
        const auto externalResult = Scan(external);
        CHECK(externalResult.complete);
        CHECK(externalResult.directCalls.size() == 1u);
        CHECK(externalResult.directCalls[0].offset == 0u);
        CHECK(externalResult.directCalls[0].length == 5u);
        CHECK(externalResult.directCalls[0].displacement == 127);
        CHECK(externalResult.directCalls[0].destinationOffset == 132);
        CHECK(!externalResult.directCalls[0].inRange);

        const auto internal = Bytes({ 0xE8, 0x00, 0x00, 0x00, 0x00, 0xC3 });
        const auto internalResult = Scan(internal);
        CHECK(internalResult.complete);
        CHECK(internalResult.directCalls.size() == 1u);
        CHECK(internalResult.directCalls[0].inRange);

        const auto duplicate = Bytes({
            0xE8, 0x0B, 0x00, 0x00, 0x00,
            0xE8, 0x06, 0x00, 0x00, 0x00,
            0xC3 });
        const auto duplicateResult = Scan(duplicate);
        CHECK(duplicateResult.complete);
        CHECK(duplicateResult.directCalls.size() == 2u);
        CHECK(duplicateResult.directCalls[0].destinationOffset == 16);
        CHECK(duplicateResult.directCalls[1].destinationOffset == 16);
    }

    void DirectTailJumpsAreReturnedAtBoundaries()
    {
        const auto shortTail = Bytes({ 0xEB, 0x03, 0xFF, 0xD0, 0xC3 });
        const auto shortResult = Scan(shortTail);
        CHECK(shortResult.complete);
        CHECK(!shortResult.unsafe);
        CHECK(shortResult.directCalls.empty());
        CHECK(shortResult.directTailJumps.size() == 1u);
        CHECK(shortResult.directTailJumps[0].offset == 0u);
        CHECK(shortResult.directTailJumps[0].length == 2u);
        CHECK(shortResult.directTailJumps[0].displacement == 3);
        CHECK(shortResult.directTailJumps[0].destinationOffset == 5);

        const auto nearTail = Bytes({
            0xE9, 0x7F, 0x00, 0x00, 0x00, 0xFF, 0xD0, 0xC3 });
        const auto nearResult = Scan(nearTail);
        CHECK(nearResult.complete);
        CHECK(nearResult.directTailJumps.size() == 1u);
        CHECK(nearResult.directTailJumps[0].offset == 0u);
        CHECK(nearResult.directTailJumps[0].length == 5u);
        CHECK(nearResult.directTailJumps[0].displacement == 127);
        CHECK(nearResult.directTailJumps[0].destinationOffset == 132);

        const auto inRange = Scan(Bytes({ 0xEB, 0x00, 0xC3 }));
        CHECK(inRange.complete);
        CHECK(inRange.directTailJumps.empty());

        // An unconditional tail has no fallthrough requirement. The bytes
        // after it are unreachable and include an unsafe indirect transfer.
        const auto noFallthrough = Scan(
            Bytes({ 0xEB, 0x03, 0xFF, 0xD0, 0x90 }));
        CHECK(noFallthrough.complete);
        CHECK(noFallthrough.directTailJumps.size() == 1u);

        // Both conditional paths reach one shared external tail. Worklist
        // deduplication keeps one deterministic edge record.
        const auto duplicateInput = Bytes({
            0x75, 0x06, 0x75, 0x04, 0x90, 0x90, 0x90, 0x90,
            0xE9, 0x7F, 0x00, 0x00, 0x00 });
        const auto duplicate = Scan(duplicateInput);
        const auto duplicateAgain = Scan(duplicateInput);
        CHECK(duplicate.complete);
        CHECK(duplicate.directTailJumps.size() == 1u);
        CHECK(duplicate.directTailJumps[0].offset == 8u);
        CHECK(duplicate.directTailJumps.size() ==
            duplicateAgain.directTailJumps.size());
        CHECK(duplicateAgain.complete);
        CHECK(duplicateAgain.directTailJumps[0].offset ==
            duplicate.directTailJumps[0].offset);
        CHECK(duplicateAgain.directTailJumps[0].length ==
            duplicate.directTailJumps[0].length);
        CHECK(duplicateAgain.directTailJumps[0].displacement ==
            duplicate.directTailJumps[0].displacement);
        CHECK(duplicateAgain.directTailJumps[0].destinationOffset ==
            duplicate.directTailJumps[0].destinationOffset);

        const auto conditionalOutside = Scan(Bytes({ 0x75, 0x7F, 0xC3 }));
        CHECK(!conditionalOutside.complete);
        CHECK(conditionalOutside.reason == FailureReason::branch_out_of_range);
        CHECK(conditionalOutside.directTailJumps.empty());

        // A reachable conditional chain exposes more than the separate tail
        // cap while remaining below the instruction and byte caps.
        const auto count = kMaximumDirectTailJumps + 1u;
        const auto conditionBytes = count * 6u;
        const auto tailBase = conditionBytes;
        std::vector<std::byte> manyTails(
            conditionBytes + count * 5u,
            static_cast<std::byte>(0x90));
        for (std::size_t index = 0u; index < count; ++index) {
            const auto condition = index * 6u;
            const auto tail = tailBase + index * 5u;
            const auto displacement = static_cast<std::int32_t>(
                tail - condition - 6u);
            manyTails[condition] = static_cast<std::byte>(0x0F);
            manyTails[condition + 1u] = static_cast<std::byte>(0x85);
            const auto encoded = static_cast<std::uint32_t>(displacement);
            for (std::size_t byte = 0u; byte < 4u; ++byte) {
                manyTails[condition + 2u + byte] = static_cast<std::byte>(
                    (encoded >> (byte * 8u)) & 0xFFu);
            }
            manyTails[tail] = static_cast<std::byte>(0xE9);
            manyTails[tail + 1u] = static_cast<std::byte>(0xFF);
            manyTails[tail + 2u] = static_cast<std::byte>(0xFF);
            manyTails[tail + 3u] = static_cast<std::byte>(0xFF);
            manyTails[tail + 4u] = static_cast<std::byte>(0x7F);
        }
        const auto tailCapped = Scan(manyTails);
        CHECK(!tailCapped.complete);
        CHECK(tailCapped.reason == FailureReason::tail_jump_cap);
    }

    void CheckedTailAddressArithmetic()
    {
        CHECK(AddSignedAddress(0x1000u, 0x1000).value() == 0x2000u);
        CHECK(AddSignedAddress(0x1000u, -0x1000).value() == 0u);
        CHECK(!AddSignedAddress(
            std::numeric_limits<std::uintptr_t>::max(), 1).has_value());
        CHECK(!AddSignedAddress(0u, -1).has_value());
        CHECK(!AddSignedAddress(
            std::numeric_limits<std::uintptr_t>::max(),
            std::numeric_limits<std::int64_t>::max()).has_value());
    }

    void EntryJumpDecoderFailsClosed()
    {
        const auto shortJump = DecodeEntryJump(Bytes({ 0xEB, 0x7F }));
        CHECK(shortJump.kind == EntryJumpKind::directRelative);
        CHECK(shortJump.length == 2u);
        CHECK(shortJump.displacement == 127);

        const auto nearJump = DecodeEntryJump(
            Bytes({ 0xE9, 0xFC, 0xFF, 0xFF, 0xFF }));
        CHECK(nearJump.kind == EntryJumpKind::directRelative);
        CHECK(nearJump.length == 5u);
        CHECK(nearJump.displacement == -4);

        CHECK(DecodeEntryJump(Bytes({ 0x90 })).kind ==
            EntryJumpKind::notJump);
        CHECK(DecodeEntryJump(Bytes({ 0x75, 0x00 })).kind ==
            EntryJumpKind::notJump);
        CHECK(DecodeEntryJump(Bytes({ 0xFF, 0xE0 })).kind ==
            EntryJumpKind::unsupported);
        CHECK(DecodeEntryJump(Bytes({ 0xFF, 0x25, 0, 0, 0, 0 })).kind ==
            EntryJumpKind::unsupported);
        CHECK(DecodeEntryJump(Bytes({ 0xE9, 0, 0 })).kind ==
            EntryJumpKind::decodeFailed);
        CHECK(DecodeEntryJump({}).kind == EntryJumpKind::decodeFailed);
    }

    void InvalidAndOutOfRangeEdgesFailClosed()
    {
        const auto truncated = Bytes({ 0x0F });
        const auto truncatedResult = Scan(truncated);
        CHECK(!truncatedResult.complete);
        CHECK(truncatedResult.truncated);
        CHECK(truncatedResult.reason == FailureReason::decode_failed);

        const auto outside = Bytes({ 0x75, 0x7F, 0xC3 });
        const auto outsideResult = Scan(outside);
        CHECK(!outsideResult.complete);
        CHECK(outsideResult.reason == FailureReason::branch_out_of_range);

        // The branch target is byte 1, the middle of the three-byte NOP.
        const auto middle = Bytes({ 0x0F, 0x1F, 0x00, 0xEB, 0xFC, 0xC3 });
        const auto middleResult = Scan(middle);
        CHECK(!middleResult.complete);
        CHECK(middleResult.reason == FailureReason::branch_target_not_boundary);

        // The conditional target is decoded first as a three-byte NOP. The
        // later fallthrough path then targets that instruction's middle.
        const auto laterMiddle = Bytes({
            0x75, 0x02, 0xEB, 0x01, 0x0F, 0x1F, 0x00, 0xC3 });
        const auto laterMiddleResult = Scan(laterMiddle);
        CHECK(!laterMiddleResult.complete);
        CHECK(laterMiddleResult.reason == FailureReason::branch_target_not_boundary);
    }

    void IndirectAndFarTransfersFailClosed()
    {
        const auto indirectCall = Bytes({ 0xFF, 0xD0 });
        const auto farCall = Bytes({ 0xFF, 0x18 });
        const auto indirectJump = Bytes({ 0xFF, 0xE0 });
        const auto farJump = Bytes({ 0xFF, 0x28 });
        CHECK(Scan(indirectCall).reason == FailureReason::indirect_call);
        CHECK(Scan(farCall).reason == FailureReason::far_call);
        CHECK(Scan(indirectJump).reason == FailureReason::indirect_jump);
        CHECK(Scan(farJump).reason == FailureReason::far_jump);

        const auto farReturn = Bytes({ 0xCB });
        const auto interrupt = Bytes({ 0xCD, 0x80 });
        const auto syscall = Bytes({ 0x0F, 0x05 });
        const auto undefined = Bytes({ 0x0F, 0x0B });
        const auto undefined0 = Bytes({ 0x0F, 0xFF, 0xC0, 0xC3 });
        const auto undefined1 = Bytes({ 0x0F, 0xB9, 0xC0, 0xC3 });
        CHECK(Scan(farReturn).reason == FailureReason::far_return);
        CHECK(Scan(interrupt).reason == FailureReason::privileged_transfer);
        CHECK(Scan(syscall).reason == FailureReason::privileged_transfer);
        CHECK(Scan(undefined).reason == FailureReason::privileged_transfer);
        const auto undefined0Result = Scan(undefined0);
        CHECK(!undefined0Result.complete);
        CHECK(undefined0Result.unsafe);
        CHECK(undefined0Result.reason == FailureReason::privileged_transfer);
        const auto undefined1Result = Scan(undefined1);
        CHECK(!undefined1Result.complete);
        CHECK(undefined1Result.unsafe);
        CHECK(undefined1Result.reason == FailureReason::privileged_transfer);

        // Zydis exposes transaction instructions outside the ordinary branch
        // categories. They remain unresolved rather than being treated as
        // ordinary fallthrough; JRCXZ/LOOP retain both graph paths.
        const auto xbegin = Bytes({ 0xC7, 0xF8, 0x00, 0x00, 0x00, 0x00, 0xC3 });
        const auto xend = Bytes({ 0x0F, 0x01, 0xD5, 0xC3 });
        const auto xabort = Bytes({ 0xC6, 0xF8, 0x00, 0xC3 });
        CHECK(Scan(xbegin).reason == FailureReason::unsupported_control_flow);
        CHECK(Scan(xend).reason == FailureReason::unsupported_control_flow);
        CHECK(Scan(xabort).reason == FailureReason::unresolved_transfer);

        const auto jrcxz = Bytes({ 0xE3, 0x01, 0x90, 0xC3 });
        const auto loop = Bytes({ 0xE2, 0x01, 0x90, 0xC3 });
        CHECK(Scan(jrcxz).complete);
        CHECK(Scan(loop).complete);
    }

    void UnreachableUnsafeBytesAndImmediateDataAreIgnored()
    {
        const auto unreachable = Bytes({
            0xEB, 0x03, 0xC3, 0xFF, 0xD0, 0xC3 });
        const auto unreachableResult = Scan(unreachable);
        CHECK(unreachableResult.complete);

        // PUSH imm32 contains E8, EB and FF bytes, none of which are
        // instruction boundaries.
        const auto immediate = Bytes({ 0x68, 0xE8, 0xEB, 0xFF, 0xFF, 0xC3 });
        const auto immediateResult = Scan(immediate);
        CHECK(immediateResult.complete);
        CHECK(immediateResult.directCalls.empty());
    }

    void CapsAndDeterminism()
    {
        const auto empty = Scan(std::span<const std::byte>{});
        CHECK(!empty.complete);
        CHECK(empty.truncated);
        CHECK(empty.reason == FailureReason::empty_range);

        const std::vector<std::byte> oversized(kMaximumFunctionBytes + 1u);
        const auto oversizedResult = Scan(oversized);
        CHECK(!oversizedResult.complete);
        CHECK(oversizedResult.rangeCapped);
        CHECK(oversizedResult.reason == FailureReason::range_capped);

        std::vector<std::byte> instructionCapped(kMaximumInstructions + 1u,
            static_cast<std::byte>(0x90));
        instructionCapped.push_back(static_cast<std::byte>(0xC3));
        const auto cappedResult = Scan(instructionCapped);
        CHECK(!cappedResult.complete);
        CHECK(cappedResult.reason == FailureReason::instruction_cap);

        std::vector<std::byte> callCapped;
        callCapped.reserve((kMaximumDirectCalls + 1u) * 5u + 1u);
        for (std::size_t index = 0u; index < kMaximumDirectCalls + 1u; ++index) {
            callCapped.push_back(static_cast<std::byte>(0xE8));
            callCapped.push_back(static_cast<std::byte>(0xFF));
            callCapped.push_back(static_cast<std::byte>(0xFF));
            callCapped.push_back(static_cast<std::byte>(0xFF));
            callCapped.push_back(static_cast<std::byte>(0x7F));
        }
        callCapped.push_back(static_cast<std::byte>(0xC3));
        const auto callCappedResult = Scan(callCapped);
        CHECK(!callCappedResult.complete);
        CHECK(callCappedResult.reason == FailureReason::call_cap);

        const auto input = Bytes({
            0x75, 0x05, 0xE8, 0x7F, 0x00, 0x00, 0x00,
            0x90, 0xEB, 0xF7, 0xC3 });
        const auto first = Scan(input);
        const auto second = Scan(input);
        CHECK(first.complete == second.complete);
        CHECK(first.reason == second.reason);
        CHECK(first.directCalls.size() == second.directCalls.size());
        CHECK(std::equal(
            first.directCalls.begin(),
            first.directCalls.end(),
            second.directCalls.begin(),
            [](const auto& left, const auto& right) {
                return left.offset == right.offset &&
                    left.length == right.length &&
                    left.displacement == right.displacement &&
                    left.destinationOffset == right.destinationOffset &&
                    left.inRange == right.inRange;
            }));
    }
}

int main()
{
    LeafRangeFallbackContract();
    StraightLineAndConcreteShortJump();
    ForwardBackwardAndConditionalBranches();
    DirectCallsAreReturnedAtBoundaries();
    DirectTailJumpsAreReturnedAtBoundaries();
    CheckedTailAddressArithmetic();
    EntryJumpDecoderFailsClosed();
    InvalidAndOutOfRangeEdgesFailClosed();
    IndirectAndFarTransfersFailClosed();
    UnreachableUnsafeBytesAndImmediateDataAreIgnored();
    CapsAndDeterminism();
    return failures == 0 ? 0 : 1;
}
