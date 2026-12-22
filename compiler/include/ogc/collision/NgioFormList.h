#pragma once

#include "ogc/records/LoadOrder.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace ogc
{
    // NGIO 2.4's default Grass-cliffs-forms list, in its own INI syntax.
    inline constexpr std::string_view kNgioDefaultCliffForms =
        "13303:Skyrim.esm;B8D38:Skyrim.esm;5092D:Skyrim.esm;24E48:Skyrim.esm;B018B:Skyrim.esm;B018C:Skyrim.esm;56AD2:Skyrim.esm;10A7F5:Skyrim.esm;5B82C:Skyrim.esm;55A69:Skyrim.esm;5C164:Skyrim.esm;97065:Skyrim.esm;135E2:Skyrim.esm;BAD90:Skyrim.esm;4D709:Skyrim.esm;B018A:Skyrim.esm;B018D:Skyrim.esm;56AD5:Skyrim.esm;22763:Skyrim.esm;5B7E1:Skyrim.esm;D37C0:Skyrim.esm;55A6B:Skyrim.esm;8976D:Skyrim.esm;897C5:Skyrim.esm;16D5F:Skyrim.esm;50928:Skyrim.esm;3ACD3:Skyrim.esm;39A8E:Skyrim.esm;B0187:Skyrim.esm;B018E:Skyrim.esm;56ACD:Skyrim.esm;1EF4A:Skyrim.esm;5B7E2:Skyrim.esm;61924:Skyrim.esm;55A6D:Skyrim.esm;197C2:Skyrim.esm;5C107:Skyrim.esm;8976E:Skyrim.esm;56ADC:Skyrim.esm;60095:Skyrim.esm;B018F:Skyrim.esm;B0190:Skyrim.esm;58EF5:Skyrim.esm;8B025:Skyrim.esm;60096:Skyrim.esm;D37B7:Skyrim.esm;B8A78:Skyrim.esm;B9528:Skyrim.esm;13976:Skyrim.esm;46186:Skyrim.esm;4D715:Skyrim.esm;B425E:Skyrim.esm;B425F:Skyrim.esm;1EF3F:Skyrim.esm;56AD7:Skyrim.esm;5B887:Skyrim.esm;1EF3C:Skyrim.esm;61925:Skyrim.esm;6A8C8:Skyrim.esm;19845:Skyrim.esm;5C16E:Skyrim.esm;9707C:Skyrim.esm;8976F:Skyrim.esm;5092B:Skyrim.esm;13A5B:Skyrim.esm;BC5CB:Skyrim.esm;6E0DD:Skyrim.esm;56AD8:Skyrim.esm;1EF4B:Skyrim.esm;5B7DE:Skyrim.esm;61923:Skyrim.esm;6A8C9:Skyrim.esm;19856:Skyrim.esm;659EE:Skyrim.esm;50931:Skyrim.esm;B0189:Skyrim.esm;98BE2:Skyrim.esm;998C9:Skyrim.esm;13974:Skyrim.esm;DFA3A:Skyrim.esm;42A88:Skyrim.esm;39B63:Skyrim.esm;B0188:Skyrim.esm;B0191:Skyrim.esm;56AD9:Skyrim.esm;D1EC2:Skyrim.esm;5B7E3:Skyrim.esm;D1EC3:Skyrim.esm;8A03E:Skyrim.esm;19885:Skyrim.esm;43947:Skyrim.esm;8976C:Skyrim.esm;897C6:Skyrim.esm";


    // An NGIO form list ("ID:Plugin;ID:Plugin"), resolved against the load
    // order as NGIO-NG 0173e22 src/Util.cpp:257-410 CachedFormList::TryParse
    // does. Membership is by runtime FormID (CachedFormList::Contains).
    struct NgioFormList
    {
        std::unordered_set<std::uint32_t> runtimeIds;
        // Entries NGIO would skip, with the reason.
        std::vector<std::string> warnings;
    };

    [[nodiscard]] NgioFormList ParseNgioFormList(
        std::string_view text,
        const FormIdResolver& resolver,
        const std::function<bool(const FormKey&)>& formExists);

    struct NgioCollisionLayersResult
    {
        std::uint64_t mask{};
        // Set when NGIO's std::stoi would throw (NGIO fails to start).
        std::string error;
    };

    // Ray-cast-collision-layers, as RaycastHelper.cpp:491-503 at 0173e22.
    [[nodiscard]] NgioCollisionLayersResult ParseNgioCollisionLayers(
        std::string_view text);
}
