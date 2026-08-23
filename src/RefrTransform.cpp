#include "RefrTransform.h"

#include "CollisionProbeContract.h"
#include "RefrTransformControlFlow.h"
#include "RefrTransformLeafRange.h"

#include <cmath>
#include <mutex>

namespace grass_oracle
{
    namespace
    {
        using collision_probe::Sha256Hex;

        constexpr std::uint32_t kGetTransformRva = 0x2E8890;
        constexpr std::uint32_t kGetTransformAddressLibraryId = 19753u;
        constexpr std::size_t kMaximumSamples = 512u;
        constexpr std::size_t kMaximumDirectCallees = 64u;
        constexpr std::size_t kMaximumFunctionBytes = 256u * 1024u;
        constexpr RE::FormID kTransformFixtureWorldspace = 0x0000003Cu;
        constexpr std::int32_t kTransformFixtureCellX = 5;
        constexpr std::int32_t kTransformFixtureCellY = 35;
        constexpr RE::FormID kTransformFixtureCell = 0x0000392Cu;
        constexpr std::string_view kTransformFixtureId =
            "tamriel-cell-0000392c-transform-set-v1";

        struct ExpectedTransformReference
        {
            RE::FormID formId{};
            std::array<std::uint32_t, 3> angleBits{};
        };

        constexpr std::array<ExpectedTransformReference, 6u>
            kExpectedTransformReferences{
                ExpectedTransformReference{
                    0x000FF3E0u,
                    { 0x4039999Au, 0x80000000u, 0x00000000u } },
                ExpectedTransformReference{
                    0x000FF3E1u,
                    { 0x00000000u, 0x00000000u, 0x00000000u } },
                ExpectedTransformReference{
                    0x000FF3F7u,
                    { 0x80000000u, 0x3F581A7Au, 0x80000000u } },
                ExpectedTransformReference{
                    0x000FF3F8u,
                    { 0x3D8E1200u, 0xBBF1F041u, 0x4096CBE4u } },
                ExpectedTransformReference{
                    0x000FF402u,
                    { 0x00000000u, 0x80000000u, 0x3FC22734u } },
                ExpectedTransformReference{
                    0x00100591u,
                    { 0x00000000u, 0x80000000u, 0x40AF7646u } },
            };
        static_assert(kExpectedTransformReferences.size() < 32u);
        constexpr std::uint32_t kAllExpectedReferencesAttached =
            (1u << kExpectedTransformReferences.size()) - 1u;

        std::atomic<bool> g_scheduled{ false };
        std::atomic<bool> g_captureScheduled{ false };
        std::atomic<bool> g_fixtureCellFullyLoaded{ false };
        std::atomic<std::uint32_t> g_observedExpectedReferences{ 0u };
        std::atomic<bool> g_observedSelectionRejected{ false };
        std::atomic<bool> g_complete{ false };
        std::atomic<std::uint32_t> g_fixtureCellFormId{ 0u };
        std::vector<std::unique_ptr<std::array<std::byte, 0x20>>> g_loadInputs;

        struct FunctionRange
        {
            std::uintptr_t begin{};
            std::uintptr_t end{};
        };

        struct PendingFunction
        {
            std::uintptr_t entry{};
            FunctionRange range{};
        };

        struct LoadedModule
        {
            std::uintptr_t base{};
            std::uintptr_t end{};
        };

        struct CodeRange
        {
            std::uint64_t targetRva{};
            std::uint64_t beginRva{};
            std::uint64_t endRva{};
            std::uint32_t size{};
            std::string digest;
            std::string module;
            bool complete{};
        };

        bool SameFunction(
            const PendingFunction& left,
            const PendingFunction& right)
        {
            return left.entry == right.entry &&
                left.range.begin == right.range.begin &&
                left.range.end == right.range.end;
        }

        bool Overlaps(
            const FunctionRange& left,
            const FunctionRange& right)
        {
            return left.begin < right.end && right.begin < left.end;
        }

        struct Sample
        {
            std::uint32_t formId{};
            std::uint32_t formType{};
            std::uint32_t parentCell{};
            std::array<std::uint32_t, 3> angle{};
            std::array<std::uint32_t, 3> location{};
            std::uint32_t scale{};
            std::array<std::uint32_t, 3> translation{};
            std::array<std::uint32_t, 9> rotation{};
            std::uint32_t outputScale{};
        };

        std::mutex g_observedSampleMutex;
        std::array<bool, kExpectedTransformReferences.size()> g_observedSeen{};
        std::vector<Sample> g_observedSamples;

        std::optional<std::string> Environment(const char* name)
        {
            std::array<char, 1024> value{};
            const auto length = GetEnvironmentVariableA(
                name,
                value.data(),
                static_cast<DWORD>(value.size()));
            if (length == 0u || length >= value.size()) {
                return std::nullopt;
            }
            return std::string(value.data(), length);
        }

        bool IsReadableRange(std::uintptr_t address, std::size_t size)
        {
            if (address == 0u || size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            auto cursor = address;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION region{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &region,
                        sizeof(region)) != sizeof(region)) {
                    return false;
                }
                const auto protection = region.Protect & 0xFFu;
                const bool readable =
                    protection == PAGE_READONLY ||
                    protection == PAGE_READWRITE ||
                    protection == PAGE_WRITECOPY ||
                    protection == PAGE_EXECUTE_READ ||
                    protection == PAGE_EXECUTE_READWRITE ||
                    protection == PAGE_EXECUTE_WRITECOPY;
                if (region.State != MEM_COMMIT ||
                    (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u ||
                    !readable) {
                    return false;
                }
                const auto base = reinterpret_cast<std::uintptr_t>(
                    region.BaseAddress);
                if (base > UINTPTR_MAX - region.RegionSize) {
                    return false;
                }
                const auto regionEnd = base + region.RegionSize;
                if (regionEnd <= cursor) {
                    return false;
                }
                cursor = regionEnd;
            }
            return true;
        }

        bool IsExecutableRange(std::uintptr_t address, std::size_t size)
        {
            if (address == 0u || size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            auto cursor = address;
            while (cursor < end) {
                MEMORY_BASIC_INFORMATION region{};
                if (VirtualQuery(
                        reinterpret_cast<const void*>(cursor),
                        &region,
                        sizeof(region)) != sizeof(region)) {
                    return false;
                }
                const auto protection = region.Protect & 0xFFu;
                const bool executable =
                    protection == PAGE_EXECUTE ||
                    protection == PAGE_EXECUTE_READ ||
                    protection == PAGE_EXECUTE_READWRITE ||
                    protection == PAGE_EXECUTE_WRITECOPY;
                if (region.State != MEM_COMMIT ||
                    (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u ||
                    !executable) {
                    return false;
                }
                const auto base = reinterpret_cast<std::uintptr_t>(
                    region.BaseAddress);
                if (base > UINTPTR_MAX - region.RegionSize) {
                    return false;
                }
                const auto regionEnd = base + region.RegionSize;
                if (regionEnd <= cursor) {
                    return false;
                }
                cursor = regionEnd;
            }
            return true;
        }

        std::optional<LoadedModule> ModuleBounds(std::uintptr_t base)
        {
            if (!IsReadableRange(base, sizeof(IMAGE_DOS_HEADER))) {
                return std::nullopt;
            }
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 ||
                static_cast<std::uintptr_t>(dos->e_lfanew) > 0x100000u ||
                base > UINTPTR_MAX - static_cast<std::uintptr_t>(dos->e_lfanew)) {
                return std::nullopt;
            }
            const auto ntAddress = base + static_cast<std::uintptr_t>(dos->e_lfanew);
            if (!IsReadableRange(ntAddress, sizeof(IMAGE_NT_HEADERS64))) {
                return std::nullopt;
            }
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(ntAddress);
            if (nt->Signature != IMAGE_NT_SIGNATURE ||
                nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
                nt->OptionalHeader.SizeOfImage == 0u ||
                base > UINTPTR_MAX - nt->OptionalHeader.SizeOfImage) {
                return std::nullopt;
            }
            return LoadedModule{ base, base + nt->OptionalHeader.SizeOfImage };
        }

        bool InModule(
            const LoadedModule& module,
            std::uintptr_t address,
            std::size_t size = 1u)
        {
            if (size == 0u || address > UINTPTR_MAX - size) {
                return false;
            }
            const auto end = address + size;
            return address >= module.base && end <= module.end;
        }

        std::optional<FunctionRange> LookupFunction(
            std::uintptr_t target,
            const LoadedModule& module)
        {
            if (!InModule(module, target) || !IsExecutableRange(target, 1u)) {
                return std::nullopt;
            }
            DWORD64 imageBase = static_cast<DWORD64>(module.base);
            const auto* entry = RtlLookupFunctionEntry(
                static_cast<DWORD64>(target),
                &imageBase,
                nullptr);
            if (!entry || imageBase != static_cast<DWORD64>(module.base) ||
                entry->BeginAddress >= entry->EndAddress ||
                module.base > UINTPTR_MAX - entry->BeginAddress ||
                module.base > UINTPTR_MAX - entry->EndAddress) {
                return std::nullopt;
            }
            const auto begin = module.base + entry->BeginAddress;
            const auto end = module.base + entry->EndAddress;
            if (target < begin || target >= end || end <= begin ||
                !InModule(module, begin, end - begin) ||
                end - begin > kMaximumFunctionBytes ||
                !IsExecutableRange(begin, end - begin) ||
                !IsReadableRange(begin, end - begin)) {
                return std::nullopt;
            }
            return FunctionRange{ begin, end };
        }

        bool HasUnwindOverlap(
            std::uintptr_t begin,
            std::uintptr_t end,
            const LoadedModule& module)
        {
            for (auto address = begin; address < end; ++address) {
                DWORD64 imageBase = static_cast<DWORD64>(module.base);
                const auto* entry = RtlLookupFunctionEntry(
                    static_cast<DWORD64>(address),
                    &imageBase,
                    nullptr);
                if (!entry) {
                    continue;
                }
                if (imageBase != static_cast<DWORD64>(module.base) ||
                    entry->BeginAddress >= entry->EndAddress ||
                    imageBase > UINTPTR_MAX - entry->BeginAddress ||
                    imageBase > UINTPTR_MAX - entry->EndAddress) {
                    return true;
                }
                const auto unwindBegin = static_cast<std::uintptr_t>(
                    imageBase + entry->BeginAddress);
                const auto unwindEnd = static_cast<std::uintptr_t>(
                    imageBase + entry->EndAddress);
                if (unwindBegin < end && begin < unwindEnd) {
                    return true;
                }
            }
            return false;
        }

        std::optional<FunctionRange> LookupLeafFunction(
            std::uintptr_t target,
            const LoadedModule& module)
        {
            for (const auto& spec : refr_leaf_range::SupportedSpecs()) {
                REL::Relocation<std::uintptr_t> startRelocation{
                    REL::ID(spec.startId) };
                REL::Relocation<std::uintptr_t> endRelocation{
                    REL::ID(spec.endId) };
                const auto resolvedStart = startRelocation.address();
                const auto resolvedEnd = endRelocation.address();
                const bool boundedSpan = resolvedStart < resolvedEnd &&
                    resolvedEnd - resolvedStart <=
                        refr_leaf_range::kMaximumEnvelopeBytes;
                const auto size = boundedSpan ?
                    resolvedEnd - resolvedStart : 0u;
                const bool moduleSpan = boundedSpan &&
                    resolvedStart >= module.base &&
                    resolvedEnd <= module.end;
                const bool readable = moduleSpan &&
                    IsReadableRange(resolvedStart, size);
                const bool executable = moduleSpan &&
                    IsExecutableRange(resolvedStart, size);
                const bool unwindOverlap = moduleSpan &&
                    HasUnwindOverlap(resolvedStart, resolvedEnd, module);
                const auto validation = refr_leaf_range::Validate(
                    spec,
                    refr_leaf_range::Candidate{
                        target,
                        resolvedStart,
                        resolvedEnd,
                        module.base,
                        module.end,
                        readable,
                        executable,
                        unwindOverlap });
                if (validation.accepted) {
                    return FunctionRange{ resolvedStart, resolvedEnd };
                }
            }
            return std::nullopt;
        }

        std::string HexBytes(std::uintptr_t address, std::size_t size)
        {
            if (!IsReadableRange(address, size)) {
                return "<unreadable>";
            }
            std::string result;
            result.reserve(size * 2u);
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(address);
            for (std::size_t index = 0u; index < size; ++index) {
                fmt::format_to(
                    std::back_inserter(result),
                    "{:02X}",
                    bytes[index]);
            }
            return result;
        }

        std::uint32_t Bits(float value)
        {
            return std::bit_cast<std::uint32_t>(value);
        }

        bool Finite(float value)
        {
            return std::isfinite(static_cast<double>(value));
        }

        void JsonString(std::string& output, std::string_view value)
        {
            output.push_back('"');
            for (const auto character : value) {
                switch (character) {
                case '"': output.append("\\\""); break;
                case '\\': output.append("\\\\"); break;
                case '\n': output.append("\\n"); break;
                case '\r': output.append("\\r"); break;
                case '\t': output.append("\\t"); break;
                default: output.push_back(character); break;
                }
            }
            output.push_back('"');
        }

        void JsonBits(
            std::string& output,
            std::span<const std::uint32_t> values)
        {
            output.push_back('[');
            for (std::size_t index = 0u; index < values.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                fmt::format_to(
                    std::back_inserter(output),
                    "{}",
                    values[index]);
            }
            output.push_back(']');
        }

        void JsonCodeRange(std::string& output, const CodeRange& range)
        {
            output.append("{\"target_rva\":");
            output.append(std::to_string(range.targetRva));
            output.append(",\"begin_rva\":");
            output.append(std::to_string(range.beginRva));
            output.append(",\"end_rva\":");
            output.append(std::to_string(range.endRva));
            output.append(",\"size\":");
            output.append(std::to_string(range.size));
            output.append(",\"sha256\":");
            JsonString(output, range.digest);
            output.append(",\"module\":");
            JsonString(output, range.module);
            output.append(",\"complete\":");
            output.append(range.complete ? "true" : "false");
            output.push_back('}');
        }

        void JsonSample(std::string& output, const Sample& sample)
        {
            output.append("{\"form_id\":");
            fmt::format_to(std::back_inserter(output), "{}", sample.formId);
            output.append(",\"form_type\":");
            output.append(std::to_string(sample.formType));
            output.append(",\"parent_cell\":");
            output.append(std::to_string(sample.parentCell));
            output.append(",\"angle_bits\":");
            JsonBits(output, sample.angle);
            output.append(",\"location_bits\":");
            JsonBits(output, sample.location);
            output.append(",\"scale_bits\":");
            output.append(std::to_string(sample.scale));
            output.append(",\"translation_bits\":");
            JsonBits(output, sample.translation);
            output.append(",\"rotation_bits\":");
            JsonBits(output, sample.rotation);
            output.append(",\"output_scale_bits\":");
            output.append(std::to_string(sample.outputScale));
            output.push_back('}');
        }

        std::optional<std::size_t> ExpectedTransformReferenceIndex(
            RE::FormID formId)
        {
            for (std::size_t index = 0u;
                 index < kExpectedTransformReferences.size();
                 ++index) {
                if (kExpectedTransformReferences[index].formId == formId) {
                    return index;
                }
            }
            return std::nullopt;
        }

        enum class SampleSelection
        {
            ignored,
            accepted,
            rejected,
        };

        void LoadTamrielTransformFixture()
        {
            auto* worldspace = RE::TESForm::LookupByID<RE::TESWorldSpace>(
                kTransformFixtureWorldspace);
            RE::TESObjectCELL* cell = nullptr;
            if (worldspace) {
                using ResolveCell = RE::TESObjectCELL*(
                    RE::TESWorldSpace*, std::int32_t, std::int32_t);
                REL::Relocation<ResolveCell> resolveCell{ REL::ID(20460) };
                auto* tes = RE::TES::GetSingleton();
                if (tes) {
                    tes->lock.Lock();
                }
                cell = resolveCell(
                    worldspace,
                    kTransformFixtureCellX,
                    kTransformFixtureCellY);
                if (tes) {
                    tes->lock.Unlock();
                }
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !cell || !cell->GetCoordinates()) {
                SKSE::log::critical(
                    "REFR transform fixture prerequisites unavailable: "
                    "player={} worldspace={} cell={} coordinates={}",
                    player != nullptr,
                    worldspace != nullptr,
                    cell != nullptr,
                    cell && cell->GetCoordinates());
                return;
            }
            const auto coordinates = *cell->GetCoordinates();
            if (cell->GetFormID() != kTransformFixtureCell ||
                coordinates.cellX != kTransformFixtureCellX ||
                coordinates.cellY != kTransformFixtureCellY) {
                SKSE::log::critical(
                    "REFR transform fixture resolved unexpected cell: "
                    "form-id={:08X} coordinates=({}, {})",
                    cell->GetFormID(),
                    coordinates.cellX,
                    coordinates.cellY);
                return;
            }
            g_fixtureCellFormId.store(
                kTransformFixtureCell,
                std::memory_order_release);
            auto input = std::make_unique<std::array<std::byte, 0x20>>();
            const float x = static_cast<float>(coordinates.cellX) * 4096.0F + 2048.0F;
            const float y = static_cast<float>(coordinates.cellY) * 4096.0F + 2048.0F;
            std::memcpy(input->data(), std::addressof(x), sizeof(x));
            std::memcpy(input->data() + 4u, std::addressof(y), sizeof(y));
            const auto* inputAddress = input->data();
            g_loadInputs.push_back(std::move(input));
            using LoadCell = void(
                RE::PlayerCharacter*,
                std::uintptr_t,
                std::uintptr_t,
                RE::TESObjectCELL*,
                int);
            REL::Relocation<LoadCell> loadCell{ REL::ID(40744) };
            SKSE::log::info(
                "REFR transform fixture loading Tamriel cell={:08X} "
                "coordinates=({}, {})",
                kTransformFixtureCell,
                coordinates.cellX,
                coordinates.cellY);
            loadCell(
                player,
                reinterpret_cast<std::uintptr_t>(inputAddress),
                reinterpret_cast<std::uintptr_t>(inputAddress + 0x10),
                cell,
                0);
        }

        SampleSelection AddSample(
            RE::TESObjectREFR* reference,
            std::uint32_t fixtureCell,
            std::array<bool, kExpectedTransformReferences.size()>& seen,
            std::vector<Sample>& samples)
        {
            if (!reference || fixtureCell != kTransformFixtureCell ||
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(reference),
                    sizeof(RE::TESObjectREFR))) {
                return SampleSelection::rejected;
            }
            const auto formId = reference->GetFormID();
            const auto expectedIndex = ExpectedTransformReferenceIndex(formId);
            const auto formType = reference->GetFormType();
            auto* parentCell = reference->GetParentCell();
            const bool readableParent = parentCell != nullptr &&
                IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(parentCell),
                    sizeof(RE::TESObjectCELL));
            if (!readableParent) {
                return expectedIndex ?
                    SampleSelection::rejected : SampleSelection::ignored;
            }
            const auto parentCellFormId = parentCell->GetFormID();
            if (!expectedIndex) {
                return parentCellFormId == fixtureCell ?
                    SampleSelection::rejected : SampleSelection::ignored;
            }
            if (formType != RE::FormType::Reference ||
                parentCellFormId != fixtureCell || seen[*expectedIndex]) {
                return SampleSelection::rejected;
            }
            const auto angle = reference->data.angle;
            const std::array<std::uint32_t, 3> angleBits{
                Bits(angle.x), Bits(angle.y), Bits(angle.z) };
            if (angleBits != kExpectedTransformReferences[*expectedIndex].angleBits) {
                return SampleSelection::rejected;
            }
            const auto insertion = std::lower_bound(
                samples.begin(),
                samples.end(),
                formId,
                [](const Sample& existing, std::uint32_t id) {
                    return existing.formId < id;
                });
            const auto insertionIndex = static_cast<std::size_t>(
                std::distance(samples.begin(), insertion));
            if (insertion != samples.end() && insertion->formId == formId) {
                return SampleSelection::rejected;
            }
            if (samples.size() >= kMaximumSamples &&
                insertionIndex >= kMaximumSamples) {
                return SampleSelection::rejected;
            }
            const auto location = reference->data.location;
            const auto scale = reference->GetScale();
            if (!Finite(angle.x) || !Finite(angle.y) || !Finite(angle.z) ||
                !Finite(location.x) || !Finite(location.y) ||
                !Finite(location.z) || !Finite(scale)) {
                return SampleSelection::rejected;
            }
            RE::NiTransform transform;
            reference->GetTransform(transform);
            if (!Finite(transform.translate.x) ||
                !Finite(transform.translate.y) ||
                !Finite(transform.translate.z) ||
                !Finite(transform.rotate.entry[0][0]) ||
                !Finite(transform.rotate.entry[0][1]) ||
                !Finite(transform.rotate.entry[0][2]) ||
                !Finite(transform.rotate.entry[1][0]) ||
                !Finite(transform.rotate.entry[1][1]) ||
                !Finite(transform.rotate.entry[1][2]) ||
                !Finite(transform.rotate.entry[2][0]) ||
                !Finite(transform.rotate.entry[2][1]) ||
                !Finite(transform.rotate.entry[2][2]) ||
                !Finite(transform.scale)) {
                return SampleSelection::rejected;
            }
            Sample sample{};
            sample.formId = formId;
            sample.formType = static_cast<std::uint32_t>(formType);
            sample.parentCell = parentCellFormId;
            sample.angle = angleBits;
            sample.location = {
                Bits(location.x), Bits(location.y), Bits(location.z) };
            sample.scale = Bits(scale);
            sample.translation = {
                Bits(transform.translate.x),
                Bits(transform.translate.y),
                Bits(transform.translate.z) };
            for (std::size_t row = 0u; row < 3u; ++row) {
                for (std::size_t column = 0u; column < 3u; ++column) {
                    sample.rotation[row * 3u + column] =
                        Bits(transform.rotate.entry[row][column]);
                }
            }
            sample.outputScale = Bits(transform.scale);
            if (samples.size() >= kMaximumSamples) {
                samples.pop_back();
            }
            samples.insert(
                samples.begin() + static_cast<std::ptrdiff_t>(insertionIndex),
                sample);
            seen[*expectedIndex] = true;
            return SampleSelection::accepted;
        }

        std::string CaptureJson(
            std::string_view status,
            std::string_view exeHash,
            std::string_view addressLibraryHash,
            std::uint64_t processToken,
            std::uint64_t targetRva,
            std::uint32_t fixtureCell,
            const FunctionRange& target,
            const std::vector<CodeRange>& ranges,
            const std::vector<Sample>& samples,
            bool calleeComplete,
            bool controlFlowComplete,
            bool sampleSelectionComplete)
        {
            std::string output;
            output.reserve(64u * 1024u);
            output.append("{\"schema\":2,\"event\":\"refr-transform-capture\",\"status\":");
            JsonString(output, status);
            output.append(",\"runtime\":\"1.6.1170.0\",\"executable_sha256\":");
            JsonString(output, exeHash);
            output.append(",\"address_library_sha256\":");
            JsonString(output, addressLibraryHash);
            output.append(",\"address_library_id\":19753,\"target_rva\":");
            output.append(std::to_string(targetRva));
            output.append(",\"process_token\":");
            output.append(std::to_string(processToken));
            output.append(",\"function_begin_rva\":");
            output.append(std::to_string(target.begin - reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr))));
            output.append(",\"function_end_rva\":");
            output.append(std::to_string(target.end - reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr))));
            output.append(",\"direct_callee_complete\":");
            output.append(calleeComplete ? "true" : "false");
            output.append(",\"control_flow_complete\":");
            output.append(controlFlowComplete ? "true" : "false");
            output.append(",\"sample_selection_complete\":");
            output.append(sampleSelectionComplete ? "true" : "false");
            output.append(",\"fixture_id\":\"");
            output.append(kTransformFixtureId);
            output.append("\",\"fixture_cell\":");
            output.append(std::to_string(fixtureCell));
            output.append(",\"code_ranges\":[");
            for (std::size_t index = 0u; index < ranges.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                JsonCodeRange(output, ranges[index]);
            }
            output.append("],\"samples\":[");
            for (std::size_t index = 0u; index < samples.size(); ++index) {
                if (index != 0u) {
                    output.push_back(',');
                }
                JsonSample(output, samples[index]);
            }
            output.append("]}");
            return output;
        }

        void Capture()
        {
            if (g_complete.exchange(true, std::memory_order_acq_rel)) {
                return;
            }
            const auto module = ModuleBounds(reinterpret_cast<std::uintptr_t>(
                GetModuleHandleW(nullptr)));
            if (!module) {
                SKSE::log::critical("REFR transform capture: module bounds unavailable");
                return;
            }
            using GetTransform = void(RE::TESObjectREFR*, RE::NiTransform&);
            REL::Relocation<GetTransform> relocation{
                REL::ID(kGetTransformAddressLibraryId) };
            const auto targetAddress = relocation.address();
            const auto targetRva = targetAddress >= module->base ?
                targetAddress - module->base : 0u;
            const auto target = LookupFunction(targetAddress, *module);
            if (!target || targetRva != kGetTransformRva) {
                SKSE::log::critical(
                    "REFR transform target rejected: id={} target-rva=0x{:X} "
                    "unwind={}",
                    kGetTransformAddressLibraryId,
                    targetRva,
                    target.has_value());
                return;
            }
            if (targetAddress != target->begin) {
                SKSE::log::critical(
                    "REFR transform target rejected: target-rva=0x{:X} "
                    "is inside unwind interval beginning at rva=0x{:X}",
                    targetRva,
                    target->begin - module->base);
                return;
            }

            std::vector<CodeRange> ranges;
            std::vector<PendingFunction> pending;
            pending.reserve(kMaximumDirectCallees + 1u);
            pending.push_back(PendingFunction{ targetAddress, *target });
            bool calleeComplete = true;
            bool controlFlowComplete = true;

            const auto queueClosureEdge =
                [&](const PendingFunction& function,
                    std::size_t siteOffset,
                    std::int64_t destinationOffset,
                    const char* edgeName) {
                    const auto siteAddress = function.range.begin + siteOffset;
                    const auto destinationAddress =
                        refr_control_flow::AddSignedAddress(
                        function.range.begin,
                        destinationOffset);
                    if (!destinationAddress) {
                        calleeComplete = false;
                        controlFlowComplete = false;
                        SKSE::log::warn(
                            "REFR transform direct {} address overflow: "
                            "site-rva=0x{:X}",
                            edgeName,
                            siteAddress - module->base);
                        return;
                    }

                    auto callee = LookupFunction(
                        *destinationAddress,
                        *module);
                    if (!callee) {
                        callee = LookupLeafFunction(
                            *destinationAddress,
                            *module);
                        if (callee) {
                            SKSE::log::info(
                                "REFR transform exact leaf fallback accepted: "
                                "target-rva=0x{:X} site-rva=0x{:X} edge={}",
                                destinationAddress.value() - module->base,
                                siteAddress - module->base,
                                edgeName);
                        }
                    }
                    if (!callee) {
                        calleeComplete = false;
                        controlFlowComplete = false;
                        SKSE::log::warn(
                            "REFR transform direct {} unresolved: "
                            "site-rva=0x{:X} target-rva=0x{:X}",
                            edgeName,
                            siteAddress - module->base,
                            destinationAddress.value() - module->base);
                        return;
                    }
                    if (*destinationAddress != callee->begin) {
                        calleeComplete = false;
                        controlFlowComplete = false;
                        SKSE::log::warn(
                            "REFR transform direct {} rejected: "
                            "site-rva=0x{:X} entry-rva=0x{:X} "
                            "unwind-begin-rva=0x{:X}",
                            edgeName,
                            siteAddress - module->base,
                            destinationAddress.value() - module->base,
                            callee->begin - module->base);
                        return;
                    }

                    const PendingFunction candidate{
                        *destinationAddress,
                        *callee };
                    bool duplicate = false;
                    for (const auto& existing : pending) {
                        if (SameFunction(existing, candidate)) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (!duplicate) {
                        for (const auto& existing : pending) {
                            if (Overlaps(existing.range, candidate.range)) {
                                calleeComplete = false;
                                controlFlowComplete = false;
                                duplicate = true;
                                SKSE::log::warn(
                                    "REFR transform inconsistent overlapping "
                                    "{} ranges: existing-rva=0x{:X} "
                                    "candidate-rva=0x{:X}",
                                    edgeName,
                                    existing.entry - module->base,
                                    candidate.entry - module->base);
                                break;
                            }
                        }
                    }
                    if (duplicate) {
                        return;
                    }
                    if (pending.size() >= kMaximumDirectCallees + 1u) {
                        calleeComplete = false;
                        controlFlowComplete = false;
                        SKSE::log::warn(
                            "REFR transform direct closure cap reached: "
                            "edge={} site-rva=0x{:X}",
                            edgeName,
                            siteAddress - module->base);
                        return;
                    }
                    pending.push_back(candidate);
                };

            for (std::size_t pendingIndex = 0u;
                 pendingIndex < pending.size();
                 ++pendingIndex) {
                if (pendingIndex >= kMaximumDirectCallees + 1u) {
                    calleeComplete = false;
                    controlFlowComplete = false;
                    break;
                }
                const PendingFunction function = pending[pendingIndex];
                const auto size = function.range.end - function.range.begin;
                if (size == 0u || size > kMaximumFunctionBytes ||
                    !IsExecutableRange(function.range.begin, size) ||
                    !IsReadableRange(function.range.begin, size)) {
                    calleeComplete = false;
                    controlFlowComplete = false;
                    break;
                }
                std::vector<std::byte> functionBytes(size);
                std::memcpy(
                    functionBytes.data(),
                    reinterpret_cast<const void*>(function.range.begin),
                    size);
                const auto analysis = refr_control_flow::Scan(
                    std::span<const std::byte>(
                        functionBytes.data(), functionBytes.size()));
                const auto functionRva = function.entry - module->base;
                ranges.push_back(CodeRange{
                    functionRva,
                    function.range.begin - module->base,
                    function.range.end - module->base,
                    static_cast<std::uint32_t>(size),
                    Sha256Hex(std::span<const std::byte>(
                        functionBytes.data(), functionBytes.size())),
                    "SkyrimSE.exe",
                    analysis.complete });
                controlFlowComplete = controlFlowComplete && analysis.complete;
                if (!analysis.complete) {
                    calleeComplete = false;
                    SKSE::log::warn(
                        "REFR transform control-flow analysis incomplete: "
                        "target-rva=0x{:X} reason={}",
                        functionRva,
                        static_cast<std::uint32_t>(analysis.reason));
                }
                for (const auto& call : analysis.directCalls) {
                    if (!call.inRange) {
                        queueClosureEdge(
                            function,
                            call.offset,
                            call.destinationOffset,
                            "callee");
                    }
                }
                for (const auto& tail : analysis.directTailJumps) {
                    queueClosureEdge(
                        function,
                        tail.offset,
                        tail.destinationOffset,
                        "tail jump");
                }
            }
            for (const auto& range : ranges) {
                SKSE::log::info(
                    "REFR code range target-rva=0x{:X} begin-rva=0x{:X} "
                    "end-rva=0x{:X} size=0x{:X} sha256={} module={}",
                    range.targetRva,
                    range.beginRva,
                    range.endRva,
                    range.size,
                    range.digest,
                    range.module);
                const auto address = module->base + range.beginRva;
                for (std::size_t offset = 0u; offset < range.size; offset += 32u) {
                    const auto count = (std::min)(std::size_t{ 32u },
                        static_cast<std::size_t>(range.size) - offset);
                    SKSE::log::info(
                        "REFR code-bytes target-rva=0x{:X} offset=0x{:X} {}",
                        range.targetRva,
                        offset,
                        HexBytes(address + offset, count));
                }
            }

            const auto fixtureCell = g_fixtureCellFormId.load(
                std::memory_order_acquire);
            std::vector<Sample> samples;
            std::array<bool, kExpectedTransformReferences.size()> seen{};
            {
                std::lock_guard lock(g_observedSampleMutex);
                samples = g_observedSamples;
                seen = g_observedSeen;
            }
            bool sampleSelectionComplete =
                fixtureCell == kTransformFixtureCell &&
                g_observedExpectedReferences.load(std::memory_order_acquire) ==
                    kAllExpectedReferencesAttached &&
                !g_observedSelectionRejected.load(std::memory_order_acquire);
            auto* fixtureCellObject =
                RE::TESForm::LookupByID<RE::TESObjectCELL>(fixtureCell);
            const bool fixtureCellReadable = fixtureCellObject &&
                IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(fixtureCellObject),
                    sizeof(RE::TESObjectCELL));
            const auto* coordinates = fixtureCellReadable ?
                fixtureCellObject->GetCoordinates() : nullptr;
            // Runtime occupants are not part of the authored stock child set.
            // Exact selection is the six-ID event allowlist; unrelated
            // runtime references never enter public samples.
            if (!fixtureCellReadable || !coordinates ||
                fixtureCellObject->GetFormID() != kTransformFixtureCell ||
                coordinates->cellX != kTransformFixtureCellX ||
                coordinates->cellY != kTransformFixtureCellY) {
                sampleSelectionComplete = false;
            }
            if (samples.size() != kExpectedTransformReferences.size() ||
                std::any_of(
                    seen.begin(),
                    seen.end(),
                    [](bool value) { return !value; })) {
                sampleSelectionComplete = false;
            }
            if (!controlFlowComplete) {
                SKSE::log::warn(
                    "REFR transform control-flow bounds are conservative: "
                    "one or more target/callee ranges contain an unsafe or "
                    "truncated transfer");
            }
            const auto status = samples.empty() ? "unsupported" :
                (!sampleSelectionComplete ? "partial-samples" :
                    (calleeComplete && controlFlowComplete ? "ready" :
                        "partial-code"));
            const auto exeHash = Environment("GRASS_ORACLE_EXE_SHA256")
                                     .value_or("<runner-metadata-missing>");
            const auto addressLibraryHash = Environment(
                "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256")
                                                .value_or("<runner-metadata-missing>");
            const auto processToken =
                (static_cast<std::uint64_t>(GetCurrentProcessId()) << 32u) ^
                static_cast<std::uint64_t>(GetTickCount64());
            SKSE::log::info(
                "{}",
                CaptureJson(
                    status,
                    exeHash,
                    addressLibraryHash,
                    processToken,
                    targetRva,
                    fixtureCell,
                    *target,
                    ranges,
                    samples,
                    calleeComplete,
                    controlFlowComplete,
                    sampleSelectionComplete));
            SKSE::log::info(
                "REFR transform capture complete: status={} samples={} "
                "direct-callee-complete={} control-flow-complete={}",
                status,
                samples.size(),
                calleeComplete,
                controlFlowComplete);
        }

        void ScheduleCapture()
        {
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                SKSE::log::critical("REFR transform capture: task interface unavailable");
                return;
            }
            tasks->AddTask([] {
                try {
                    Capture();
                } catch (const std::bad_alloc&) {
                    SKSE::log::critical(
                        "REFR transform capture aborted: allocation failure");
                } catch (...) {
                    SKSE::log::critical(
                        "REFR transform capture aborted: unknown exception");
                }
            });
        }

        void MaybeScheduleCapture()
        {
            if (!g_fixtureCellFullyLoaded.load(std::memory_order_acquire) ||
                g_observedExpectedReferences.load(std::memory_order_acquire) !=
                    kAllExpectedReferencesAttached ||
                g_captureScheduled.exchange(
                    true,
                    std::memory_order_acq_rel)) {
                return;
            }
            SKSE::log::info(
                "REFR transform exact fixture and all six references "
                "attached; scheduling capture");
            ScheduleCapture();
        }

        class ReferenceAttachSink final :
            public RE::BSTEventSink<RE::TESCellAttachDetachEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(
                const RE::TESCellAttachDetachEvent* event,
                RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
            {
                if (!event || !event->reference ||
                    !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(event->reference),
                        sizeof(RE::TESObjectREFR))) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto index = ExpectedTransformReferenceIndex(
                    event->reference->GetFormID());
                if (!index) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (event->attached == 0u) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                SampleSelection selection;
                {
                    std::lock_guard lock(g_observedSampleMutex);
                    selection = g_observedSeen[*index] ?
                        SampleSelection::ignored :
                        AddSample(
                            event->reference,
                            g_fixtureCellFormId.load(
                                std::memory_order_acquire),
                            g_observedSeen,
                            g_observedSamples);
                }
                if (selection == SampleSelection::rejected) {
                    g_observedSelectionRejected.store(
                        true,
                        std::memory_order_release);
                }
                const auto bit = static_cast<std::uint32_t>(1u << *index);
                g_observedExpectedReferences.fetch_or(
                    bit,
                    std::memory_order_acq_rel);
                MaybeScheduleCapture();
                return RE::BSEventNotifyControl::kContinue;
            }

            static ReferenceAttachSink* GetSingleton()
            {
                static ReferenceAttachSink singleton;
                return std::addressof(singleton);
            }
        };

        class CellFullyLoadedSink final :
            public RE::BSTEventSink<RE::TESCellFullyLoadedEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(
                const RE::TESCellFullyLoadedEvent* event,
                RE::BSTEventSource<RE::TESCellFullyLoadedEvent>*) override
            {
                if (!event || !event->cell ||
                    g_fixtureCellFormId.load(std::memory_order_acquire) !=
                        kTransformFixtureCell ||
                    !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(event->cell),
                        sizeof(RE::TESObjectCELL)) ||
                    event->cell->GetFormID() != kTransformFixtureCell) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto* coordinates = event->cell->GetCoordinates();
                if (!coordinates ||
                    coordinates->cellX != kTransformFixtureCellX ||
                    coordinates->cellY != kTransformFixtureCellY) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                SKSE::log::info(
                    "REFR transform exact fixture cell fully loaded");
                g_fixtureCellFullyLoaded.store(
                    true,
                    std::memory_order_release);
                MaybeScheduleCapture();
                return RE::BSEventNotifyControl::kContinue;
            }

            static CellFullyLoadedSink* GetSingleton()
            {
                static CellFullyLoadedSink singleton;
                return std::addressof(singleton);
            }
        };

        class MenuSink final :
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(
                const RE::MenuOpenCloseEvent* event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!event || !event->opening ||
                    event->menuName != RE::MainMenu::MENU_NAME ||
                    g_scheduled.exchange(true, std::memory_order_acq_rel)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                SKSE::log::info("REFR transform fixture scheduling controlled cell load");
                auto* events = RE::ScriptEventSourceHolder::GetSingleton();
                auto* tasks = SKSE::GetTaskInterface();
                if (!events || !tasks) {
                    SKSE::log::critical(
                        "REFR transform fixture scheduling prerequisites "
                        "unavailable: events={} tasks={}",
                        events != nullptr,
                        tasks != nullptr);
                    return RE::BSEventNotifyControl::kContinue;
                }
                events->AddEventSink(ReferenceAttachSink::GetSingleton());
                events->AddEventSink(CellFullyLoadedSink::GetSingleton());
                tasks->AddTask(LoadTamrielTransformFixture);
                return RE::BSEventNotifyControl::kContinue;
            }

            static MenuSink* GetSingleton()
            {
                static MenuSink singleton;
                return std::addressof(singleton);
            }
        };

        void MessageHandler(SKSE::MessagingInterface::Message* message)
        {
            if (!message || message->type != SKSE::MessagingInterface::kDataLoaded) {
                return;
            }
            if (auto* ui = RE::UI::GetSingleton()) {
                ui->AddEventSink(MenuSink::GetSingleton());
                SKSE::log::info("REFR transform fixture trigger active");
            } else {
                SKSE::log::critical("REFR transform fixture: UI unavailable");
            }
        }
    }

    bool InstallRefrTransform(std::uintptr_t moduleBase)
    {
        if (moduleBase == 0u || !ModuleBounds(moduleBase)) {
            SKSE::log::critical("REFR transform mode: invalid module base");
            return false;
        }
        using GetTransform = void(RE::TESObjectREFR*, RE::NiTransform&);
        REL::Relocation<GetTransform> relocation{
            REL::ID(kGetTransformAddressLibraryId) };
        const auto target = relocation.address();
        const auto rva = target >= moduleBase ? target - moduleBase : 0u;
        const auto module = ModuleBounds(moduleBase);
        if (!module || rva != kGetTransformRva ||
            !LookupFunction(target, *module)) {
            SKSE::log::critical(
                "REFR transform mode: ID {} resolved to unexpected target "
                "rva=0x{:X} or has no exact unwind interval",
                kGetTransformAddressLibraryId,
                rva);
            return false;
        }
        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging || !messaging->RegisterListener(MessageHandler)) {
            SKSE::log::critical("REFR transform mode: listener registration failed");
            return false;
        }
        SKSE::log::info(
            "REFR transform mode active: runtime=1.6.1170.0 "
            "CommonLibSSE-NG=b93280e832f263dbef44e44cbe2936622a02f91a "
            "GetTransform-id={} target-rva=0x{:X}",
            kGetTransformAddressLibraryId,
            rva);
        return true;
    }
}
