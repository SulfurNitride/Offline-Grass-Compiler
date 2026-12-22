#include "Instrumentation.h"

#include "ContextHook.h"

#include <cstdio>
#include <cstdlib>

namespace grass_oracle
{
    namespace
    {
        constexpr std::uint32_t kLoopReadyRva = 0x2039EE;
        constexpr std::uint32_t kCandidateSeamRva = 0x203E74;
        constexpr std::uint32_t kPackInputRva = 0x203F03;
        constexpr std::uint32_t kOrientationReadyRva = 0x2041E9;
        constexpr std::uint32_t kCommitRva = 0x204303;
        constexpr std::uint32_t kFixtureClonePrerequisiteRva = 0x519419;
        constexpr std::uint32_t kRandomSeedRva = 0xCCA2D0;
        constexpr std::uint32_t kPositionDrawsReadyRva = 0x203B7D;
        constexpr std::uint32_t kLightingDrawReadyRva = 0x203EB5;
        constexpr std::uint32_t kRotationDrawReadyRva = 0x203F64;
        constexpr std::uint32_t kHeightDrawReadyRva = 0x2042BA;
        // The row-advance join (addss xmm13, xmm10). Reached from 0x203D1C
        // (xor edx, edx) and directly by NGIO-NG's ray-cast reject.
        constexpr std::uint32_t kRowAdvanceRva = 0x203D1E;
        // ID 15383: rbx = the loaded grass model's root children[0], used
        // directly as the shape whose +0x158/+0x15A counts size CGID groups.
        constexpr std::uint32_t kGrassShapeRva = 0x2047E3;
        // GRASS_ORACLE_TRACE_LIMIT raises every per-hook log limit, so a
        // whole loaded cell grid can be traced (default: the original
        // Riverwood fixture limits).
        std::size_t kEntryLimit = 16;
        std::size_t kCandidateLimit = 128;
        std::size_t kCommitLimit = 64;
        std::size_t kPackingLimit = 64;
        std::size_t kSeedLimit = 16;
        // GRASS_ORACLE_FIXTURE_CELL="x,y" selects the Tamriel cell the
        // fixture loads (default: Riverwood, 4,-12).
        // GRASS_ORACLE_TRACE_SEED=N logs only while the hooking thread is
        // generating a cell whose grass RNG seed is N (cellX * cellY).
        std::uint32_t g_traceSeed = 0;
        bool g_traceSeedSet = false;
        thread_local bool t_traceThisCell = true;
        std::int32_t g_fixtureCellX = 4;
        std::int32_t g_fixtureCellY = -12;

        // GRASS_ORACLE_SKIP_SEAM=1 leaves 0x203E74 to NGIO-NG, whose ray-cast
        // patch uses the same address.
        bool SkipCandidateSeam()
        {
            char buffer[8]{};
            return GetEnvironmentVariableA(
                       "GRASS_ORACLE_SKIP_SEAM", buffer, sizeof(buffer)) > 0;
        }

        void ReadTraceEnvironment()
        {
            char buffer[64]{};
            const auto limitLength = GetEnvironmentVariableA(
                "GRASS_ORACLE_TRACE_LIMIT", buffer, sizeof(buffer));
            if (limitLength > 0 && limitLength < sizeof(buffer)) {
                const auto limit =
                    static_cast<std::size_t>(std::strtoull(buffer, nullptr, 10));
                if (limit > 0) {
                    kEntryLimit = kCandidateLimit = kCommitLimit =
                        kPackingLimit = kSeedLimit = limit;
                }
            }
            const auto seedLength = GetEnvironmentVariableA(
                "GRASS_ORACLE_TRACE_SEED", buffer, sizeof(buffer));
            if (seedLength > 0 && seedLength < sizeof(buffer)) {
                g_traceSeed = static_cast<std::uint32_t>(
                    std::strtoul(buffer, nullptr, 10));
                g_traceSeedSet = true;
            }
            const auto cellLength = GetEnvironmentVariableA(
                "GRASS_ORACLE_FIXTURE_CELL", buffer, sizeof(buffer));
            if (cellLength > 0 && cellLength < sizeof(buffer)) {
                int x = 0;
                int y = 0;
                if (std::sscanf(buffer, "%d,%d", &x, &y) == 2) {
                    g_fixtureCellX = x;
                    g_fixtureCellY = y;
                }
            }
            SKSE::log::info(
                "Stage1 trace settings: limit={} fixture-cell=({}, {})",
                kCommitLimit,
                g_fixtureCellX,
                g_fixtureCellY);
        }

        std::atomic<std::size_t> g_entryCount{ 0 };
        std::atomic<std::size_t> g_candidateCount{ 0 };
        std::atomic<std::size_t> g_commitCount{ 0 };
        std::atomic<std::size_t> g_packInputCount{ 0 };
        std::atomic<std::size_t> g_orientationCount{ 0 };
        std::atomic<bool> g_completionLogged{ false };
        std::atomic<bool> g_fixtureReadyLogged{ false };
        std::atomic<bool> g_clonePrerequisiteLogged{ false };
        std::atomic<bool> g_callerWindowLogged{ false };
        std::atomic<bool> g_landTextureDataLogged{ false };
        std::atomic<std::size_t> g_randomSeedCount{ 0 };
        std::atomic<std::size_t> g_positionDrawCount{ 0 };
        std::atomic<std::size_t> g_rowAdvanceCount{ 0 };
        std::atomic<std::size_t> g_lightingDrawCount{ 0 };
        std::atomic<std::size_t> g_rotationDrawCount{ 0 };
        std::atomic<std::size_t> g_heightDrawCount{ 0 };

        void ConfigureFixtureGrassSettings()
        {
            auto* settings = RE::INISettingCollection::GetSingleton();
            if (!settings) {
                SKSE::log::critical(
                    "Stage1 fixture settings: INI collection unavailable");
                return;
            }

            struct GrassSetting
            {
                const char* name;
                bool value;
            };
            constexpr std::array settingsToApply{
                GrassSetting{ "bAllowLoadGrass:Grass", false },
                GrassSetting{ "bAllowCreateGrass:Grass", true },
                GrassSetting{ "bGenerateGrassDataFiles:Grass", true },
            };
            for (const auto& requested : settingsToApply) {
                auto* setting = settings->GetSetting(requested.name);
                if (!setting) {
                    SKSE::log::critical(
                        "Stage1 fixture settings: '{}' unavailable",
                        requested.name);
                    continue;
                }
                setting->data.b = requested.value;
                SKSE::log::info(
                    "Stage1 fixture settings: {}={}",
                    requested.name,
                    requested.value);
            }
        }

        void LoadRiverwoodFixture()
        {
            constexpr RE::FormID kTamrielWorldspace = 0x0000003C;
            const std::int32_t kRiverwoodCellX = g_fixtureCellX;
            const std::int32_t kRiverwoodCellY = g_fixtureCellY;
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* worldspace = RE::TESForm::LookupByID<RE::TESWorldSpace>(
                kTamrielWorldspace);
            RE::TESObjectCELL* cell = nullptr;
            if (worldspace) {
                using ResolveCell = RE::TESObjectCELL*(
                    RE::TESWorldSpace*,
                    std::int32_t,
                    std::int32_t);
                REL::Relocation<ResolveCell> resolveCell{ REL::ID(20460) };
                auto* tes = RE::TES::GetSingleton();
                if (tes) {
                    tes->lock.Lock();
                }
                cell = resolveCell(
                    worldspace,
                    kRiverwoodCellX,
                    kRiverwoodCellY);
                if (tes) {
                    tes->lock.Unlock();
                }
            }
            if (!player || !cell || !cell->GetCoordinates()) {
                SKSE::log::critical(
                    "Stage1 fixture: Riverwood prerequisites unavailable: "
                    "player={} worldspace={} cell={} coordinates={}",
                    player != nullptr,
                    worldspace != nullptr,
                    cell != nullptr,
                    cell && cell->GetCoordinates());
                return;
            }

            const auto coordinates = *cell->GetCoordinates();
            // The engine consumes this allocation asynchronously. This single
            // fixture intentionally retains it until process shutdown, matching
            // the lifetime used by the audited scheduler call path.
            auto* position = new std::array<std::byte, 0x20>{};
            const float x =
                static_cast<float>(coordinates.cellX) * 4096.0F + 2048.0F;
            const float y =
                static_cast<float>(coordinates.cellY) * 4096.0F + 2048.0F;
            std::memcpy(position->data(), std::addressof(x), sizeof(x));
            std::memcpy(position->data() + 4, std::addressof(y), sizeof(y));

            SKSE::log::info(
                "Stage1 fixture invoking engine cell-load seam: "
                "cell={:08X} coordinates=({}, {}) position=({:.1f},{:.1f},0.0)",
                cell->GetFormID(),
                coordinates.cellX,
                coordinates.cellY,
                x,
                y);
            using LoadCell = void(
                RE::PlayerCharacter*,
                std::uintptr_t,
                std::uintptr_t,
                RE::TESObjectCELL*,
                int);
            REL::Relocation<LoadCell> loadCell{ REL::ID(40744) };
            loadCell(
                player,
                reinterpret_cast<std::uintptr_t>(position->data()),
                reinterpret_cast<std::uintptr_t>(position->data() + 0x10),
                cell,
                0);
        }

        class FixtureMenuSink final :
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(
                const RE::MenuOpenCloseEvent* event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!event) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                if (event->menuName == RE::Console::MENU_NAME) {
                    SKSE::log::info(
                        "Stage1 console menu {}",
                        event->opening ? "opened" : "closed");
                }

                if (!event->opening ||
                    event->menuName != RE::MainMenu::MENU_NAME ||
                    g_fixtureReadyLogged.exchange(
                        true,
                        std::memory_order_acq_rel)) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                char noFixture[8]{};
                if (GetEnvironmentVariableA(
                        "GRASS_ORACLE_NO_FIXTURE", noFixture, sizeof(noFixture)) > 0) {
                    SKSE::log::info(
                        "Stage1 fixture disabled; hooks only (GRASS_ORACLE_NO_FIXTURE)");
                    return RE::BSEventNotifyControl::kContinue;
                }
                ConfigureFixtureGrassSettings();
                auto* tasks = SKSE::GetTaskInterface();
                if (!tasks) {
                    SKSE::log::critical(
                        "Stage1 fixture: SKSE task interface unavailable");
                    return RE::BSEventNotifyControl::kContinue;
                }
                SKSE::log::info(
                    "Stage1 fixture scheduling direct Riverwood cell load");
                tasks->AddTask(LoadRiverwoodFixture);
                return RE::BSEventNotifyControl::kContinue;
            }

            static FixtureMenuSink* GetSingleton()
            {
                static FixtureMenuSink singleton;
                return std::addressof(singleton);
            }
        };

        bool IsReadableRange(std::uintptr_t address, std::size_t size)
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
                const auto protection = region.Protect & 0xFFu;
                const bool readable =
                    protection == PAGE_READONLY ||
                    protection == PAGE_READWRITE ||
                    protection == PAGE_WRITECOPY ||
                    protection == PAGE_EXECUTE_READ ||
                    protection == PAGE_EXECUTE_READWRITE ||
                    protection == PAGE_EXECUTE_WRITECOPY;
                if (region.State != MEM_COMMIT ||
                    (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
                    !readable) {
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

        template <class T>
        std::optional<T> Read(std::uintptr_t address)
        {
            if (!IsReadableRange(address, sizeof(T))) {
                return std::nullopt;
            }
            T value{};
            std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(T));
            return value;
        }

        float XmmScalar(const M128A& value)
        {
            return std::bit_cast<float>(
                static_cast<std::uint32_t>(value.Low & 0xFFFFFFFFu));
        }

        std::string HexBytes(std::uintptr_t address, std::size_t size)
        {
            if (!IsReadableRange(address, size)) {
                return "<unreadable>";
            }
            std::string output;
            output.reserve(size * 2);
            const auto* bytes =
                reinterpret_cast<const std::uint8_t*>(address);
            for (std::size_t index = 0; index < size; ++index) {
                fmt::format_to(
                    std::back_inserter(output),
                    "{:02X}",
                    bytes[index]);
            }
            return output;
        }

        std::string HexWords(const std::array<std::uint16_t, 16>& words)
        {
            std::string output;
            output.reserve(16 * 5);
            for (std::size_t index = 0; index < words.size(); ++index) {
                if (index != 0) {
                    output.push_back(' ');
                }
                fmt::format_to(
                    std::back_inserter(output),
                    "{:04X}",
                    words[index]);
            }
            return output;
        }

        bool SignatureMatches(
            std::uintptr_t address,
            std::span<const std::uint8_t> signature)
        {
            return IsReadableRange(address, signature.size()) &&
                   std::memcmp(
                       reinterpret_cast<const void*>(address),
                       signature.data(),
                       signature.size()) == 0;
        }

        void CaptureCallerWindow(const CONTEXT& context)
        {
            if (g_callerWindowLogged.exchange(true, std::memory_order_acq_rel)) {
                return;
            }
            const auto returnAddress = Read<std::uintptr_t>(context.Rbp + 0x158)
                                           .value_or(0);
            const auto module = GetModuleHandleW(nullptr);
            const auto moduleBase = reinterpret_cast<std::uintptr_t>(module);
            constexpr std::size_t kBytesBeforeReturn = 0x1000;
            constexpr std::size_t kBytesAfterReturn = 0x100;
            if (!module || returnAddress < moduleBase + kBytesBeforeReturn) {
                SKSE::log::warn(
                    "Stage1 caller capture unavailable: return=0x{:016X}",
                    returnAddress);
                return;
            }
            const auto start = returnAddress - kBytesBeforeReturn;
            constexpr auto size = kBytesBeforeReturn + kBytesAfterReturn;
            if (!IsReadableRange(start, size)) {
                SKSE::log::warn(
                    "Stage1 caller capture unreadable: return=0x{:016X}",
                    returnAddress);
                return;
            }
            SKSE::log::info(
                "Stage1 caller capture: return-rva=+0x{:X} start-rva=+0x{:X} "
                "size=0x{:X}",
                returnAddress - moduleBase,
                start - moduleBase,
                size);
            constexpr std::size_t kBytesPerLine = 32;
            for (std::size_t offset = 0; offset < size;
                 offset += kBytesPerLine) {
                const auto count =
                    (std::min)(kBytesPerLine, size - offset);
                SKSE::log::info(
                    "CallerCode +0x{:04X}: {}",
                    offset,
                    HexBytes(start + offset, count));
            }
        }

        void OnLoopReady(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_entryCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kEntryLimit) {
                return;
            }
            const auto grassParam = Read<std::uintptr_t>(context.R14 + 0x20)
                                        .value_or(0);
            const auto moduleBase = reinterpret_cast<std::uintptr_t>(
                GetModuleHandleW(nullptr));
            const auto halfExtent = Read<std::uint32_t>(context.R13 + 0x78)
                                        .value_or(0);
            const auto vertexInset = Read<std::uint32_t>(context.R13 + 0x70)
                                         .value_or(0);
            const auto patchBasePointer =
                Read<std::uintptr_t>(context.R14 + 0x18).value_or(0);
            const auto patchBaseX =
                Read<float>(patchBasePointer).value_or(0.0F);
            const auto patchBaseY =
                Read<float>(patchBasePointer + sizeof(float)).value_or(0.0F);
            const auto positionRange = Read<float>(grassParam + 0x0C)
                                           .value_or(0.0F);
            const auto minGrassSize = Read<std::int32_t>(
                moduleBase + 0x1FD6430).value_or(0);
            CaptureCallerWindow(context);
            SKSE::log::info(
                "Stage1 entry seq={} thread={} grid={} half-extent={} "
                "vertex-inset={} patch-base=({:.9g},{:.9g}) "
                "position-range={:.9g} min-grass-size={} output=0x{:016X} "
                "input=0x{:016X} param=0x{:016X} context48={} param50={}",
                sequence,
                GetCurrentThreadId(),
                static_cast<std::uint32_t>(context.R8),
                halfExtent,
                vertexInset,
                patchBaseX,
                patchBaseY,
                positionRange,
                minGrassSize,
                context.R13,
                context.R14,
                grassParam,
                HexBytes(context.R14, 0x48),
                HexBytes(grassParam, 0x50));
        }

        void OnFixtureClonePrerequisite(CONTEXT& context)
        {
            if (g_clonePrerequisiteLogged.exchange(
                    true,
                    std::memory_order_acq_rel)) {
                return;
            }
            const auto sceneTemplate =
                Read<std::uintptr_t>(context.Rcx + 0x2040).value_or(0);
            SKSE::log::info(
                "Stage1 clone prerequisite: owner=0x{:016X} "
                "scene-template=0x{:016X} tes=0x{:016X} "
                "main=0x{:016X} player=0x{:016X}",
                context.Rcx,
                sceneTemplate,
                reinterpret_cast<std::uintptr_t>(RE::TES::GetSingleton()),
                reinterpret_cast<std::uintptr_t>(RE::Main::GetSingleton()),
                reinterpret_cast<std::uintptr_t>(
                    RE::PlayerCharacter::GetSingleton()));
        }

        void OnCandidateAccepted(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_candidateCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCandidateLimit) {
                return;
            }
            const auto x = Read<float>(context.Rsp + 0x50);
            const auto y = Read<float>(context.Rsp + 0x54);
            const auto normalX = Read<float>(context.Rsp + 0x40);
            const auto normalY = Read<float>(context.Rsp + 0x44);
            const auto normalZ = Read<float>(context.Rsp + 0x48);
            const auto formID = Read<std::uint32_t>(context.Rbx + 0x08);
            const auto positionRange = Read<float>(context.Rbx + 0x0C);
            const auto heightRange = Read<float>(context.Rbx + 0x10);
            const auto colorRange = Read<float>(context.Rbx + 0x14);
            const auto flags = Read<std::uint32_t>(context.Rbx + 0x20);
            if (!x || !y || !normalX || !normalY || !normalZ || !formID ||
                !positionRange || !heightRange || !colorRange || !flags) {
                SKSE::log::warn(
                    "Stage1 candidate seq={} unreadable context",
                    sequence);
                return;
            }
            if (!g_landTextureDataLogged.exchange(
                    true,
                    std::memory_order_acq_rel)) {
                const auto landFormId = Read<std::uint32_t>(context.Rdi + 0x14)
                                            .value_or(0);
                const auto loadedData = Read<std::uintptr_t>(context.Rdi + 0x40)
                                            .value_or(0);
                constexpr std::size_t kTexturePlaneOffset = 0x1230;
                constexpr std::size_t kQuadrants = 4;
                constexpr std::size_t kVerticesPerQuadrant = 289;
                constexpr std::size_t kBytesPerVertex = 6;
                constexpr std::size_t kTexturePlaneSize =
                    kQuadrants * kVerticesPerQuadrant * kBytesPerVertex;
                const auto texturePlane = loadedData == 0 ?
                    0 : loadedData + kTexturePlaneOffset;
                SKSE::log::info(
                    "Stage1 LAND texture plane: form={:08X} "
                    "loaded=0x{:016X} offset=0x{:X} size=0x{:X}",
                    landFormId,
                    loadedData,
                    kTexturePlaneOffset,
                    kTexturePlaneSize);
                constexpr std::size_t kBytesPerLine = 32;
                for (std::size_t offset = 0;
                     offset < kTexturePlaneSize;
                     offset += kBytesPerLine) {
                    const auto count = (std::min)(
                        kBytesPerLine,
                        kTexturePlaneSize - offset);
                    SKSE::log::info(
                        "LandTexture +0x{:04X}: {}",
                        offset,
                        HexBytes(texturePlane + offset, count));
                }
            }
            SKSE::log::info(
                "Stage1 candidate seq={} thread={} land=0x{:016X} "
                "form={:08X} xyz=({:.9g},{:.9g},{:.9g}) "
                "normal=({:.9g},{:.9g},{:.9g}) ranges=({:.9g},{:.9g},{:.9g}) "
                "flags={:08X}",
                sequence,
                GetCurrentThreadId(),
                context.Rdi,
                *formID,
                *x,
                *y,
                XmmScalar(context.Xmm7),
                *normalX,
                *normalY,
                *normalZ,
                *positionRange,
                *heightRange,
                *colorRange,
                *flags);
        }

        std::string RttiName(std::uintptr_t object)
        {
            // MSVC x64: vtable[-1] is the complete object locator; its +0x0C
            // is the image-relative TypeDescriptor, whose name is at +0x10.
            const auto vtable = Read<std::uintptr_t>(object).value_or(0);
            const auto locator = vtable ?
                Read<std::uintptr_t>(vtable - sizeof(std::uintptr_t)).value_or(0) : 0;
            const auto typeRva = locator ?
                Read<std::uint32_t>(locator + 0x0C).value_or(0) : 0;
            const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            if (!typeRva) {
                return "<unknown>";
            }
            const auto name = base + typeRva + 0x10;
            std::string text;
            for (std::size_t index = 0; index < 96; ++index) {
                const auto ch = Read<char>(name + index);
                if (!ch || *ch == '\0') {
                    break;
                }
                text.push_back(*ch);
            }
            return text;
        }

        void OnGrassShape(CONTEXT& context)
        {
            const auto shape = static_cast<std::uintptr_t>(context.Rbx);
            const auto triangles = Read<std::uint16_t>(shape + 0x158);
            const auto vertices = Read<std::uint16_t>(shape + 0x15A);
            const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            const auto vtable = Read<std::uintptr_t>(shape).value_or(0);
            SKSE::log::info(
                "Stage1 grass-shape thread={} shape=0x{:X} type={} vtable=+0x{:X} "
                "triangles={} vertices={}",
                GetCurrentThreadId(),
                shape,
                RttiName(shape),
                vtable > base ? vtable - base : 0,
                triangles ? static_cast<int>(*triangles) : -1,
                vertices ? static_cast<int>(*vertices) : -1);
        }

        void OnPackInput(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_packInputCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kPackingLimit) {
                return;
            }
            const auto candidateX = Read<float>(context.Rsp + 0x50);
            const auto candidateY = Read<float>(context.Rsp + 0x54);
            const auto fitsToSlope = Read<std::uint8_t>(context.Rbx + 0x22);
            if (!candidateX || !candidateY || !fitsToSlope) {
                SKSE::log::warn(
                    "Stage1 pack-input seq={} unreadable context",
                    sequence);
                return;
            }
            SKSE::log::info(
                "Stage1 pack-input seq={} thread={} "
                "candidate=({:.9g},{:.9g},{:.9g}) "
                "packed=({:.9g},{:.9g},{:.9g},{:.9g}) fits-to-slope={}",
                sequence,
                GetCurrentThreadId(),
                *candidateX,
                *candidateY,
                XmmScalar(context.Xmm7),
                XmmScalar(context.Xmm9),
                XmmScalar(context.Xmm11),
                XmmScalar(context.Xmm7),
                XmmScalar(context.Xmm6),
                *fitsToSlope != 0);
        }

        void OnOrientationReady(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_orientationCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kPackingLimit) {
                return;
            }
            const std::array<std::optional<float>, 3> locals{
                Read<float>(context.Rbp - 0x3C),
                Read<float>(context.Rbp - 0x44),
                Read<float>(context.Rbp - 0x38),
            };
            const auto last = Read<float>(context.Rbp - 0x40);
            if (!locals[0] || !locals[1] || !locals[2] || !last) {
                SKSE::log::warn(
                    "Stage1 orientation seq={} unreadable context",
                    sequence);
                return;
            }
            SKSE::log::info(
                "Stage1 orientation seq={} thread={} values="
                "({:.9g},{:.9g},{:.9g}) "
                "({:.9g},{:.9g},{:.9g}) "
                "({:.9g},{:.9g},{:.9g})",
                sequence,
                GetCurrentThreadId(),
                XmmScalar(context.Xmm11),
                XmmScalar(context.Xmm7),
                XmmScalar(context.Xmm8),
                *locals[0],
                XmmScalar(context.Xmm6),
                XmmScalar(context.Xmm9),
                *locals[1],
                *locals[2],
                *last);
        }

        void OnRecordCommitted(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_commitCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCommitLimit) {
                return;
            }
            const auto outputIndex = static_cast<std::uint32_t>(context.Rsi);
            const auto output = Read<std::uintptr_t>(context.R13 + 0x80);
            if (!output || *output == 0 || outputIndex < 16) {
                SKSE::log::warn(
                    "Stage1 commit seq={} invalid output index={} pointer={}",
                    sequence,
                    outputIndex,
                    output ? *output : 0);
                return;
            }
            const auto recordAddress =
                *output + static_cast<std::uintptr_t>(outputIndex - 16) * 2;
            if (!IsReadableRange(recordAddress, 32)) {
                SKSE::log::warn(
                    "Stage1 commit seq={} unreadable record=0x{:016X}",
                    sequence,
                    recordAddress);
                return;
            }
            std::array<std::uint16_t, 16> words{};
            std::memcpy(
                words.data(),
                reinterpret_cast<const void*>(recordAddress),
                sizeof(words));
            const auto formID = Read<std::uint32_t>(context.Rbx + 0x08)
                                    .value_or(0);
            SKSE::log::info(
                "Stage1 commit seq={} thread={} form={:08X} "
                "word-index={} words={}",
                sequence,
                GetCurrentThreadId(),
                formID,
                outputIndex - 16,
                HexWords(words));

            if (sequence + 1 == kCommitLimit &&
                !g_completionLogged.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::info(
                    "Stage-1 capture complete: entries={} candidates={} "
                    "commits={} limit={}",
                    g_entryCount.load(std::memory_order_relaxed),
                    g_candidateCount.load(std::memory_order_relaxed),
                    g_commitCount.load(std::memory_order_relaxed),
                    kCommitLimit);
            }
        }

        void OnRandomSeed(CONTEXT& context)
        {
            if (g_traceSeedSet) {
                t_traceThisCell =
                    static_cast<std::uint32_t>(context.Rdx) == g_traceSeed;
                if (!t_traceThisCell) {
                    return;
                }
            }
            const auto sequence =
                g_randomSeedCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kSeedLimit) {
                return;
            }
            SKSE::log::info(
                "Stage1 rng-seed seq={} thread={} object=0x{:016X} seed={}",
                sequence,
                GetCurrentThreadId(),
                context.Rcx,
                static_cast<std::uint32_t>(context.Rdx));
        }

        void OnPositionDrawsReady(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_positionDrawCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCandidateLimit) {
                return;
            }
            const auto low = [](const M128A& value) {
                float result{};
                std::memcpy(&result, &value, sizeof(result));
                return result;
            };
            // Loop registers at the top of this candidate (see the offline
            // GrassEngineLoopState): xmm7 density weight, xmm8 block cell x,
            // xmm11 half cell width, xmm13 row centre, [rsp+0x38] column
            // centre, [rsp+0x70] column x centre term.
            SKSE::log::info(
                "Stage1 rng-position seq={} thread={} x-draw={} y-draw={} "
                "xmm7={} xmm8={} xmm11={} xmm13={} col={} colterm={} "
                "reload7={} reload8={} reload11={}",
                sequence,
                GetCurrentThreadId(),
                static_cast<std::uint32_t>(context.Rdi),
                static_cast<std::uint32_t>(context.Rax),
                low(context.Xmm7),
                low(context.Xmm8),
                low(context.Xmm11),
                low(context.Xmm13),
                Read<float>(context.Rsp + 0x38).value_or(-1.0F),
                Read<float>(context.Rsp + 0x70).value_or(-1.0F),
                Read<float>(context.Rbp + 0x168).value_or(-1.0F),
                Read<float>(context.Rbp + 0x170).value_or(-1.0F),
                Read<float>(context.Rbp + 0x160).value_or(-1.0F));
        }

        void OnRowAdvance(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_rowAdvanceCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCandidateLimit) {
                return;
            }
            float row{};
            std::memcpy(&row, &context.Xmm13, sizeof(row));
            SKSE::log::info(
                "Stage1 row-advance seq={} thread={} edx={} r15d={} "
                "row-centre={} rows={}",
                sequence,
                GetCurrentThreadId(),
                static_cast<std::uint32_t>(context.Rdx),
                static_cast<std::uint32_t>(context.R15),
                row,
                static_cast<std::uint32_t>(
                    Read<std::uint64_t>(context.Rbp).value_or(0)));
        }

        void OnLightingDrawReady(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_lightingDrawCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCommitLimit) {
                return;
            }
            SKSE::log::info(
                "Stage1 rng-lighting seq={} thread={} draw={}",
                sequence,
                GetCurrentThreadId(),
                static_cast<std::uint32_t>(context.Rax));
        }

        void OnRotationDrawReady(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_rotationDrawCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCommitLimit) {
                return;
            }
            SKSE::log::info(
                "Stage1 rng-rotation seq={} thread={} draw={}",
                sequence,
                GetCurrentThreadId(),
                static_cast<std::uint32_t>(context.Rax));
        }

        void OnHeightDrawReady(CONTEXT& context)
        {
            if (!t_traceThisCell) {
                return;
            }
            const auto sequence =
                g_heightDrawCount.fetch_add(1, std::memory_order_relaxed);
            if (sequence >= kCommitLimit) {
                return;
            }
            SKSE::log::info(
                "Stage1 rng-height seq={} thread={} draw={}",
                sequence,
                GetCurrentThreadId(),
                static_cast<std::uint32_t>(context.Rax));
        }
    }

    bool InstallInstrumentation(std::uintptr_t moduleBase)
    {
        ReadTraceEnvironment();
        constexpr std::array<std::uint8_t, 6> entrySignature{
            0x33, 0xD2, 0x8B, 0xF2, 0x8B, 0xC2
        };
        constexpr std::array<std::uint8_t, 5> candidateSignature{
            0xF3, 0x0F, 0x10, 0x75, 0x98
        };
        constexpr std::array<std::uint8_t, 9> commitSignature{
            0xF3, 0x44, 0x0F, 0x10, 0x9D,
            0x60, 0x01, 0x00, 0x00
        };
        constexpr std::array<std::uint8_t, 9> packInputSignature{
            0x8B, 0xD6, 0x49, 0x8B, 0x8D, 0x80, 0x00, 0x00, 0x00
        };
        constexpr std::array<std::uint8_t, 7> orientationSignature{
            0x49, 0x8B, 0x8D, 0x80, 0x00, 0x00, 0x00
        };
        constexpr std::array<std::uint8_t, 7> clonePrerequisiteSignature{
            0x48, 0x8B, 0x89, 0x40, 0x20, 0x00, 0x00
        };
        constexpr std::array<std::uint8_t, 6> randomSeedSignature{
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x20
        };
        constexpr std::array<std::uint8_t, 5> positionDrawSignature{
            0x8B, 0xC8, 0x0F, 0x57, 0xFF
        };
        constexpr std::array<std::uint8_t, 5> lightingDrawSignature{
            0x8B, 0xC0, 0x0F, 0x57, 0xD2
        };
        constexpr std::array<std::uint8_t, 6> rotationDrawSignature{
            0x8B, 0xC8, 0x45, 0x0F, 0x57, 0xDB
        };
        constexpr std::array<std::uint8_t, 5> heightDrawSignature{
            0x8B, 0xC8, 0x0F, 0x57, 0xC0
        };
        const auto entryAddress = moduleBase + kLoopReadyRva;
        const auto candidateAddress = moduleBase + kCandidateSeamRva;
        const auto packInputAddress = moduleBase + kPackInputRva;
        const auto orientationAddress = moduleBase + kOrientationReadyRva;
        const auto commitAddress = moduleBase + kCommitRva;
        const auto clonePrerequisiteAddress =
            moduleBase + kFixtureClonePrerequisiteRva;
        const auto randomSeedAddress = moduleBase + kRandomSeedRva;
        const auto positionDrawAddress = moduleBase + kPositionDrawsReadyRva;
        const auto lightingDrawAddress = moduleBase + kLightingDrawReadyRva;
        const auto rotationDrawAddress = moduleBase + kRotationDrawReadyRva;
        const auto heightDrawAddress = moduleBase + kHeightDrawReadyRva;
        const auto rowAdvanceAddress = moduleBase + kRowAdvanceRva;
        constexpr std::array<std::uint8_t, 5> rowAdvanceSignature{
            0xF3, 0x45, 0x0F, 0x58, 0xEA
        };
        constexpr std::array<std::uint8_t, 7> grassShapeSignature{
            0x48, 0x8B, 0x83, 0x28, 0x01, 0x00, 0x00
        };
        const auto grassShapeAddress = moduleBase + kGrassShapeRva;
        if (!SignatureMatches(entryAddress, entrySignature) ||
            (!SkipCandidateSeam() &&
             !SignatureMatches(candidateAddress, candidateSignature)) ||
            !SignatureMatches(packInputAddress, packInputSignature) ||
            !SignatureMatches(orientationAddress, orientationSignature) ||
            !SignatureMatches(commitAddress, commitSignature) ||
            !SignatureMatches(
                clonePrerequisiteAddress,
                clonePrerequisiteSignature) ||
            !SignatureMatches(randomSeedAddress, randomSeedSignature) ||
            !SignatureMatches(positionDrawAddress, positionDrawSignature) ||
            !SignatureMatches(lightingDrawAddress, lightingDrawSignature) ||
            !SignatureMatches(rotationDrawAddress, rotationDrawSignature) ||
            !SignatureMatches(heightDrawAddress, heightDrawSignature) ||
            (SkipCandidateSeam() &&
             !SignatureMatches(rowAdvanceAddress, rowAdvanceSignature)) ||
            !SignatureMatches(grassShapeAddress, grassShapeSignature)) {
            SKSE::log::critical(
                "Stage1 signature validation failed; no hooks installed");
            return false;
        }

        // The generated stubs are small; reserve only what this plugin needs so
        // SKSE retains branch-pool capacity for its own later startup hooks.
        SKSE::AllocTrampoline(8192);
        if (!context_hook::Install(
                entryAddress,
                static_cast<int>(entrySignature.size()),
                OnLoopReady,
                -static_cast<int>(entrySignature.size())) ||
            (!SkipCandidateSeam() &&
             !context_hook::Install(
                candidateAddress,
                static_cast<int>(candidateSignature.size()),
                OnCandidateAccepted,
                -static_cast<int>(candidateSignature.size()))) ||
            !context_hook::Install(
                packInputAddress,
                static_cast<int>(packInputSignature.size()),
                OnPackInput,
                -static_cast<int>(packInputSignature.size())) ||
            !context_hook::Install(
                orientationAddress,
                static_cast<int>(orientationSignature.size()),
                OnOrientationReady,
                -static_cast<int>(orientationSignature.size())) ||
            !context_hook::Install(
                commitAddress,
                static_cast<int>(commitSignature.size()),
                OnRecordCommitted,
                -static_cast<int>(commitSignature.size())) ||
            !context_hook::Install(
                clonePrerequisiteAddress,
                static_cast<int>(clonePrerequisiteSignature.size()),
                OnFixtureClonePrerequisite,
                -static_cast<int>(clonePrerequisiteSignature.size())) ||
            !context_hook::Install(
                randomSeedAddress,
                static_cast<int>(randomSeedSignature.size()),
                OnRandomSeed,
                -static_cast<int>(randomSeedSignature.size())) ||
            !context_hook::Install(
                positionDrawAddress,
                static_cast<int>(positionDrawSignature.size()),
                OnPositionDrawsReady,
                -static_cast<int>(positionDrawSignature.size())) ||
            !context_hook::Install(
                lightingDrawAddress,
                static_cast<int>(lightingDrawSignature.size()),
                OnLightingDrawReady,
                -static_cast<int>(lightingDrawSignature.size())) ||
            !context_hook::Install(
                rotationDrawAddress,
                static_cast<int>(rotationDrawSignature.size()),
                OnRotationDrawReady,
                -static_cast<int>(rotationDrawSignature.size())) ||
            (SkipCandidateSeam() &&
             !context_hook::Install(
                rowAdvanceAddress,
                static_cast<int>(rowAdvanceSignature.size()),
                OnRowAdvance,
                -static_cast<int>(rowAdvanceSignature.size()))) ||
            !context_hook::Install(
                heightDrawAddress,
                static_cast<int>(heightDrawSignature.size()),
                OnHeightDrawReady,
                -static_cast<int>(heightDrawSignature.size())) ||
            !context_hook::Install(
                grassShapeAddress,
                static_cast<int>(grassShapeSignature.size()),
                OnGrassShape,
                -static_cast<int>(grassShapeSignature.size()))) {
            SKSE::log::critical("Stage1 hook installation failed");
            return false;
        }
        SKSE::log::info(
            "Stage1 hooks active: loop=+0x{:X} candidate=+0x{:X} "
            "pack-input=+0x{:X} orientation=+0x{:X} commit=+0x{:X} "
            "clone-prerequisite=+0x{:X} limits=({},{},{},{})",
            kLoopReadyRva,
            kCandidateSeamRva,
            kPackInputRva,
            kOrientationReadyRva,
            kCommitRva,
            kFixtureClonePrerequisiteRva,
            kEntryLimit,
            kCandidateLimit,
            kCommitLimit,
            kPackingLimit);
        return true;
    }

    bool InstallFixtureTrigger()
    {
        auto* dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            SKSE::log::critical(
                "Stage1 fixture trigger: data handler unavailable at kDataLoaded");
            return false;
        }
        const auto loadedModCount = dataHandler->GetLoadedModCount();
        SKSE::log::info(
            "Stage1 fixture preflight: loaded full plugins={}",
            loadedModCount);
        const auto* loadedMods = dataHandler->GetLoadedMods();
        for (std::uint8_t index = 0; index < loadedModCount; ++index) {
            const auto* file = loadedMods[index];
            SKSE::log::info(
                "Stage1 fixture preflight: plugin[{}]='{}'",
                index,
                file ? file->GetFilename() : std::string_view("<null>"));
        }
        auto* ui = RE::UI::GetSingleton();
        if (!ui) {
            SKSE::log::critical(
                "Stage1 fixture trigger: UI singleton unavailable at kDataLoaded");
            return false;
        }
        ui->AddEventSink(FixtureMenuSink::GetSingleton());
        SKSE::log::info(
            "Stage1 fixture trigger: listening for Main Menu event");
        return true;
    }

}
