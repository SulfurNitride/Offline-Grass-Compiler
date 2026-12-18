#include "PCH.h"

#include "CollisionProbe.h"
#include "Instrumentation.h"
#include "LandTextureSelectionProbe.h"
#include "LandSupplierProbe.h"
#include "LargeReferenceRuntimeCapture.h"
#include "RefrTransform.h"

namespace
{
    std::optional<std::string> ReadEnvironmentValue(const char* name)
    {
        std::array<char, 1024> buffer{};
        const auto length = GetEnvironmentVariableA(
            name,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));
        if (length == 0u) {
            return std::nullopt;
        }
        if (length >= buffer.size()) {
            return std::string{};
        }
        return std::string(buffer.data(), length);
    }

    std::optional<bool> InstallOptInMode()
    {
        const auto mode = ReadEnvironmentValue("GRASS_ORACLE_MODE");
        if (!mode) {
            return std::nullopt;
        }
        if (*mode != "collision-loader") {
            if (*mode == "land-texture-v6") {
                return grass_oracle::InstallLandTextureSelectionProbeV6();
            }
            if (*mode == "land-texture-v7") {
                return grass_oracle::InstallLandTextureSelectionProbeV7();
            }
            if (*mode == "loaded-code-attestation-v8") {
                return grass_oracle::InstallLoadedCodeAttestationProbe();
            }
            if (*mode == "land-supplier-v1") {
                return grass_oracle::InstallLandSupplierProbe();
            }
            if (*mode == "large-ref-merge") {
                return grass_oracle::InstallLargeReferenceRuntimeCapture();
            }
            if (*mode == "refr-transform") {
                if (!grass_oracle::InstallRefrTransform(
                        REL::Module::get().base())) {
                    SKSE::log::critical(
                        "refr-transform mode rejected its runtime target");
                    return false;
                }
                return true;
            }
            SKSE::log::critical(
                "Unsupported GRASS_ORACLE_MODE '{}'; refusing startup",
                *mode);
            return false;
        }
        const auto model = ReadEnvironmentValue("GRASS_ORACLE_COLLISION_MODEL");
        if (!model || model->empty()) {
            SKSE::log::critical(
                "GRASS_ORACLE_COLLISION_MODEL is required for collision-loader mode");
            return false;
        }
        if (!grass_oracle::InstallCollisionProbe(*model)) {
            SKSE::log::critical(
                "Collision-loader mode rejected its explicit model input");
            return false;
        }
        return true;
    }

    struct CaptureRange
    {
        std::string_view name;
        std::uint32_t rva;
        std::size_t size;
    };

    // SkyrimSE.exe 1.6.1170.0 only. These are module-relative addresses,
    // resolved from the pinned Address Library database and audited call path.
    constexpr std::uint32_t kCandidateFunctionRva = 0x203810;
    constexpr std::uint32_t kCandidateFunctionEndRva = 0x204350;
    constexpr std::uint32_t kCandidateCallerRva = 0x201610;
    constexpr std::uint32_t kCandidateCallerEndRva = 0x202240;
    constexpr std::uint32_t kCandidateSeamRva = 0x203E74;
    constexpr std::uint32_t kFixtureCrashLeafRva = 0xD17E90;
    constexpr std::uint32_t kFixtureLoadSeamRva = 0x74C0D0;
    constexpr std::uint32_t kFixtureCrashCallerRva = 0x5193B0;
    constexpr std::uint32_t kFloatToHalfRva = 0xE19360;
    constexpr std::uint32_t kHalfToFloatRva = 0xE19410;
    constexpr std::uint32_t kLandSampleHelperRva = 0x2A9AA0;
    constexpr std::uint32_t kLandSampleHelper2Rva = 0x2A9BC0;
    constexpr std::uint32_t kGrassParamBuilderRva = 0x2A9F90;
    constexpr std::uint32_t kGrassParamBuilderEndRva = 0x2AA87E;
    constexpr std::uint32_t kNormalizedTextureSampleRva = 0x2A5590;
    constexpr std::uint32_t kNormalizedTextureSampleEndRva = 0x2A5650;
    constexpr std::uint32_t kRandomSingletonRva = 0x1E5190;
    constexpr std::uint32_t kRandomSingletonEndRva = 0x1E5220;
    constexpr std::uint32_t kRandomBoundedRva = 0xCCA350;
    constexpr std::uint32_t kRandomBoundedEndRva = 0xCCA4D0;
    constexpr std::uint32_t kRandomConstructorSeedRva = 0xCCA270;
    constexpr std::uint32_t kLandCandidateQueryRva = 0x2A9390;
    constexpr std::uint32_t kLandCandidateQueryEndRva = 0x2A98C0;
    constexpr std::uint32_t kLandSurfaceQueryRva = 0x2AB450;
    constexpr std::uint32_t kLandSurfaceQueryEndRva = 0x2ABF60;
    constexpr std::uint32_t kLandInitializerRva = 0x2ACF00;
    constexpr std::uint32_t kLandInitializerEndRva = 0x2AD0E0;
    constexpr std::uint32_t kLandDataAllocationRva = 0x2AEC50;
    constexpr std::uint32_t kLandDataAllocationEndRva = 0x2AEF00;
    constexpr std::uint32_t kLandCoordinateInitializerRva = 0x2B69F0;
    constexpr std::uint32_t kLandCoordinateInitializerEndRva = 0x2B6A20;
    constexpr std::uint32_t kWorldspaceDefaultHeightRva = 0x3077A0;
    constexpr std::uint32_t kWorldspaceDefaultHeightEndRva = 0x3077F0;
    constexpr std::uint32_t kLandPercentClearRva = 0x153CF48;
    constexpr std::uint32_t kLandPercentClearEndRva = 0x153CF4E;
    constexpr std::uint32_t kLandOutputHelpersRva = 0x2ADCF0;
    constexpr std::uint32_t kLandOutputHelpersEndRva = 0x2ADF3A;
    constexpr std::uint32_t kFallbackSurfaceTestRva = 0x19FFC0;
    constexpr std::uint32_t kFallbackSurfacePointRva = 0x1A0100;
    constexpr std::uint32_t kFallbackSurfaceNormalRva = 0x1A0240;
    constexpr std::uint32_t kFallbackSurfaceNormalEndRva = 0x1A0350;

    constexpr std::array kCaptureRanges{
        CaptureRange{
            "candidate-caller-full",
            kCandidateCallerRva,
            kCandidateCallerEndRva - kCandidateCallerRva },
        CaptureRange{
            "candidate-function-full",
            kCandidateFunctionRva,
            kCandidateFunctionEndRva - kCandidateFunctionRva },
        CaptureRange{
            "fixture-crash-leaf",
            kFixtureCrashLeafRva,
            0xC7 },
        CaptureRange{
            "fixture-load-seam",
            kFixtureLoadSeamRva,
            0x402 },
        CaptureRange{
            "fixture-crash-caller",
            kFixtureCrashCallerRva,
            0x217 },
        CaptureRange{
            "float-to-half",
            kFloatToHalfRva,
            kHalfToFloatRva - kFloatToHalfRva },
        CaptureRange{
            "half-to-float",
            kHalfToFloatRva,
            0x80 },
        CaptureRange{
            "land-sample-helper",
            kLandSampleHelperRva,
            kLandSampleHelper2Rva - kLandSampleHelperRva },
        CaptureRange{
            "land-sample-helper-2",
            kLandSampleHelper2Rva,
            kGrassParamBuilderRva - kLandSampleHelper2Rva },
        CaptureRange{
            "grass-param-builder",
            kGrassParamBuilderRva,
            kGrassParamBuilderEndRva - kGrassParamBuilderRva },
        CaptureRange{
            "normalized-texture-sample",
            kNormalizedTextureSampleRva,
            kNormalizedTextureSampleEndRva - kNormalizedTextureSampleRva },
        CaptureRange{
            "land-candidate-query",
            kLandCandidateQueryRva,
            kLandCandidateQueryEndRva - kLandCandidateQueryRva },
        CaptureRange{
            "land-surface-query",
            kLandSurfaceQueryRva,
            kLandSurfaceQueryEndRva - kLandSurfaceQueryRva },
        CaptureRange{
            "land-initializer",
            kLandInitializerRva,
            kLandInitializerEndRva - kLandInitializerRva },
        CaptureRange{
            "land-data-allocation",
            kLandDataAllocationRva,
            kLandDataAllocationEndRva - kLandDataAllocationRva },
        CaptureRange{
            "land-coordinate-initializer",
            kLandCoordinateInitializerRva,
            kLandCoordinateInitializerEndRva - kLandCoordinateInitializerRva },
        CaptureRange{
            "worldspace-default-height",
            kWorldspaceDefaultHeightRva,
            kWorldspaceDefaultHeightEndRva - kWorldspaceDefaultHeightRva },
        CaptureRange{
            "land-percent-clear",
            kLandPercentClearRva,
            kLandPercentClearEndRva - kLandPercentClearRva },
        CaptureRange{
            "land-output-helpers",
            kLandOutputHelpersRva,
            kLandOutputHelpersEndRva - kLandOutputHelpersRva },
        CaptureRange{
            "fallback-surface-test",
            kFallbackSurfaceTestRva,
            kFallbackSurfacePointRva - kFallbackSurfaceTestRva },
        CaptureRange{
            "fallback-surface-point",
            kFallbackSurfacePointRva,
            kFallbackSurfaceNormalRva - kFallbackSurfacePointRva },
        CaptureRange{
            "fallback-surface-normal",
            kFallbackSurfaceNormalRva,
            kFallbackSurfaceNormalEndRva - kFallbackSurfaceNormalRva },
        CaptureRange{
            "random-singleton",
            kRandomSingletonRva,
            kRandomSingletonEndRva - kRandomSingletonRva },
        CaptureRange{
            "random-constructor-seed",
            kRandomConstructorSeedRva,
            kRandomBoundedRva - kRandomConstructorSeedRva },
        CaptureRange{
            "random-bounded",
            kRandomBoundedRva,
            kRandomBoundedEndRva - kRandomBoundedRva },
    };

    bool IsExecutableProtection(DWORD protection)
    {
        switch (protection & 0xFFu) {
        case PAGE_EXECUTE:
        case PAGE_EXECUTE_READ:
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:
            return true;
        default:
            return false;
        }
    }

    bool IsExecutableRange(std::uintptr_t address, std::size_t size)
    {
        if (address == 0 || size == 0 || address > UINTPTR_MAX - size) {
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
            if (region.State != MEM_COMMIT ||
                (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
                !IsExecutableProtection(region.Protect)) {
                return false;
            }

            const auto regionBase =
                reinterpret_cast<std::uintptr_t>(region.BaseAddress);
            if (regionBase > UINTPTR_MAX - region.RegionSize) {
                return false;
            }
            const auto regionEnd = regionBase + region.RegionSize;
            if (regionEnd <= cursor) {
                return false;
            }
            cursor = regionEnd;
        }
        return true;
    }


    std::string HexBytes(std::uintptr_t address, std::size_t size)
    {
        std::string result;
        result.reserve(size * 3);
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(address);
        for (std::size_t index = 0; index < size; ++index) {
            if (index != 0) {
                result.push_back(' ');
            }
            fmt::format_to(std::back_inserter(result), "{:02X}", bytes[index]);
        }
        return result;
    }


    bool InitializeLogging()
    {
        auto directory = SKSE::log::log_directory();
        if (!directory) {
            return false;
        }
        *directory /= "GrassOracle.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(
            directory->string(), true);
        auto logger =
            std::make_shared<spdlog::logger>("GrassOracle", std::move(sink));
        spdlog::set_default_logger(std::move(logger));
        spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");
        spdlog::set_level(spdlog::level::info);
        spdlog::flush_on(spdlog::level::info);
        return true;
    }

    bool IsSupportedRuntime(const REL::Version& version)
    {
        return version.major() == 1 && version.minor() == 6 &&
               version.patch() == 1170 && version.build() == 0;
    }

    std::string LoadedModulePath(const wchar_t* moduleName)
    {
        const auto module = GetModuleHandleW(moduleName);
        if (!module) {
            return "<not-loaded>";
        }

        std::array<wchar_t, 32768> buffer{};
        const auto length = GetModuleFileNameW(
            module,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));
        if (length == 0 || length >= buffer.size()) {
            return "<path-unavailable>";
        }
        return std::filesystem::path(
                   std::wstring_view(buffer.data(), length))
            .string();
    }

    bool CaptureLoadedCode()
    {
        const auto module = GetModuleHandleW(nullptr);
        if (!module) {
            SKSE::log::critical("Could not resolve the SkyrimSE.exe module base");
            return false;
        }
        const auto moduleBase = reinterpret_cast<std::uintptr_t>(module);

        SKSE::log::info(
            "Read-only capture beginning: module-base=0x{:016X} "
            "candidate-seam-rva=+0x{:X}",
            moduleBase,
            kCandidateSeamRva);
        SKSE::log::info(
            "Loaded module paths: d3dx9_42='{}' flowchartx64='{}'",
            LoadedModulePath(L"d3dx9_42.dll"),
            LoadedModulePath(L"flowchartx64.dll"));

        constexpr std::size_t bytesPerLine = 32;
        for (const auto& range : kCaptureRanges) {
            if (moduleBase > UINTPTR_MAX - range.rva) {
                SKSE::log::critical("Address overflow for {}", range.name);
                return false;
            }
            const auto address = moduleBase + range.rva;
            const bool executable = IsExecutableRange(address, range.size);
            SKSE::log::info(
                "Range {} rva=+0x{:X} size=0x{:X} executable={}",
                range.name,
                range.rva,
                range.size,
                executable);
            if (!executable) {
                SKSE::log::critical(
                    "Capture aborted: {} is not a committed executable range",
                    range.name);
                return false;
            }

            for (std::size_t offset = 0; offset < range.size;
                 offset += bytesPerLine) {
                const auto count =
                    (std::min)(bytesPerLine, range.size - offset);
                SKSE::log::info(
                    "Code {} +0x{:03X}: {}",
                    range.name,
                    offset,
                    HexBytes(address + offset, count));
            }
        }

        SKSE::log::info("Read-only code capture complete");
        return true;
    }

    void MessageHandler(SKSE::MessagingInterface::Message* message)
    {
        if (message &&
            message->type == SKSE::MessagingInterface::kDataLoaded) {
            SKSE::log::info("Stage1 lifecycle: kDataLoaded");
            grass_oracle::InstallFixtureTrigger();
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    try {
        SKSE::Init(skse);
        if (!InitializeLogging()) {
            return false;
        }

        const auto version = REL::Module::get().version();
        SKSE::log::info(
            "GrassOracle v{} loading on runtime {}.{}.{}.{}",
            GRASS_ORACLE_VERSION,
            version.major(),
            version.minor(),
            version.patch(),
            version.build());
        if (!IsSupportedRuntime(version)) {
            SKSE::log::critical(
                "Unsupported runtime; expected exactly 1.6.1170.0");
            return false;
        }

        if (const auto optIn = InstallOptInMode(); optIn) {
            return *optIn;
        }

        if (!CaptureLoadedCode()) {
            return false;
        }

        if (!grass_oracle::InstallInstrumentation(
                REL::Module::get().base())) {
            return false;
        }
        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging || !messaging->RegisterListener(MessageHandler)) {
            SKSE::log::critical("Could not register Stage1 message listener");
            return false;
        }
        return true;
    } catch (const std::exception& error) {
        SKSE::log::critical("GrassOracle initialization failed: {}", error.what());
        return false;
    } catch (...) {
        SKSE::log::critical("GrassOracle initialization failed: unknown error");
        return false;
    }
}
