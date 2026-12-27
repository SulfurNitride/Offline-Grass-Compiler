#include "ogc/gamebryo/World.h"
#include "ogc/gamebryo/Objects.h"

#include "ogc/gamebryo/CacheFormat.h"

#include "ogc/records/LoadOrder.h"
#include "ogc/records/PlacedReferenceRecords.h"
#include "ogc/records/PluginScanner.h"
#include "ogc/records/RecordReader.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>

namespace ogc::gamebryo
{
    namespace
    {
        constexpr std::uint32_t Tag(const char (&t)[5])
        {
            return std::uint32_t(std::uint8_t(t[0])) | std::uint32_t(std::uint8_t(t[1])) << 8 |
                std::uint32_t(std::uint8_t(t[2])) << 16 | std::uint32_t(std::uint8_t(t[3])) << 24;
        }

        [[noreturn]] void Fail(const std::string& text) { throw std::runtime_error(text); }

        std::vector<std::byte> ReadFile(const std::filesystem::path& path)
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file) Fail("cannot open " + path.string());
            std::vector<std::byte> bytes(std::size_t(file.tellg()));
            file.seekg(0);
            file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()));
            if (!file) Fail("cannot read " + path.string());
            return bytes;
        }

        std::string Lower(std::string text)
        {
            for (auto& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
            return text;
        }

        // The subrecords of one record. The first of each type counts.
        class Fields
        {
        public:
            Fields(std::span<const std::byte> plugin, const ogc::PluginRecord& record)
                : payload_(ogc::ReadRecordPayload(plugin, record))
            {
                if (!payload_) Fail("record payload: " + payload_.error);
                auto scan = ogc::ScanSubrecords(payload_.bytes);
                if (!scan) Fail("subrecords: " + scan.error);
                fields_ = std::move(scan.subrecords);
            }

            std::span<const std::byte> Payload() const { return payload_.bytes; }

            std::optional<std::span<const std::byte>> Find(std::uint32_t type) const
            {
                for (const auto& field : fields_) {
                    if (field.type == type) {
                        return Payload().subspan(field.dataOffset, field.dataSize);
                    }
                }
                return std::nullopt;
            }

            template <class T>
            std::optional<T> Value(std::uint32_t type, std::size_t offset = 0) const
            {
                const auto data = Find(type);
                if (!data || data->size() < offset + sizeof(T)) return std::nullopt;
                T value;
                std::memcpy(&value, data->data() + offset, sizeof value);
                return value;
            }

            // The FormIDs in every subrecord of this type.
            std::vector<std::uint32_t> All(std::uint32_t type) const
            {
                std::vector<std::uint32_t> values;
                for (const auto& field : fields_) {
                    if (field.type != type || field.dataSize < 4) continue;
                    std::memcpy(&values.emplace_back(), Payload().data() + field.dataOffset, 4);
                }
                return values;
            }

            std::string Text(std::uint32_t type) const
            {
                const auto data = Find(type);
                return data ? Text(*data) : std::string{};
            }

            static std::string Text(std::span<const std::byte> data)
            {
                std::string text(reinterpret_cast<const char*>(data.data()), data.size());
                return text.substr(0, text.find('\0'));
            }

            // Every subrecord in order: its type and its data.
            template <class Visit>
            void Each(const Visit& visit) const
            {
                for (const auto& field : fields_) visit(field.type, Payload().subspan(field.dataOffset, field.dataSize));
            }

        private:
            ogc::RecordPayloadResult payload_;
            std::vector<ogc::Subrecord> fields_;
        };

        void FillTextures(Land& land, const ogc::LandscapeRecord& record,
            const Rules& rules, const auto& resolve, std::map<std::string, std::size_t>& notes)
        {
            for (const auto& layer : record.layers) {
                const auto texture = resolve(layer.textureFormId);
                if (!layer.alphaLayer) {
                    land.base[layer.quadrant] = texture;
                    continue;
                }
                int number = layer.layerNumber;
                if (number >= rules.textureLayers) {
                    ++notes["texture layer over the game's limit"];
                    if (!rules.clampTextureLayers) continue;
                    number = rules.textureLayers - 1;
                }
                const auto index = std::size_t(number);
                land.layer[layer.quadrant][index] = texture;
                auto& points = land.opacity[layer.quadrant];
                if (points.empty()) points.resize(kSide * kSide);
                for (const auto& alpha : layer.alpha) {
                    points[alpha.position][index] = alpha.opacity;
                }
            }
        }
    }

    World LoadWorld(const Game& game, const std::vector<std::filesystem::path>& paths,
        const std::string& worldspace, const Skip& skip)
    {
        World world;
        LoadWorlds(game, paths, worldspace, [&](World loaded) { world = std::move(loaded); }, skip);
        return world;
    }

    void LoadWorlds(const Game& game, const std::vector<std::filesystem::path>& paths,
        const std::string& worldspace, const std::function<void(World)>& use, const Skip& skip)
    {
        std::vector<std::vector<std::byte>> files;
        std::vector<ogc::PluginIndex> indexes;
        std::vector<ogc::PluginHeader> headers;
        for (const auto& path : paths) {
            files.push_back(ReadFile(path));
            const auto name = path.filename().string();
            auto scan = ogc::ScanPlugin(files.back(), game.plugins);
            if (!scan) Fail(name + ": " + scan.error);
            auto header = ogc::DecodePluginHeader(files.back(), scan.index, name);
            if (!header) Fail(name + ": " + header.error);
            indexes.push_back(std::move(scan.index));
            headers.push_back(std::move(header.value));
        }
        const auto resolver = ogc::FormIdResolver::Create(headers);
        if (!resolver) Fail(resolver.error);
        auto winners = ogc::ResolveWinningRecords(headers, indexes);
        if (!winners) Fail(winners.error);

        World common;  // what every worldspace shares
        common.rules = game.rules;
        const auto runtime = [&](const ogc::FormKey& key) {
            const auto id = resolver.value.EncodeRuntimeFormId(key);
            if (!id) Fail(id.error);
            return id.value;
        };
        // A FormID as written in a plugin; 0 if it is null or resolves to nothing.
        const auto resolve = [&](std::size_t plugin, std::uint32_t raw) -> std::uint32_t {
            const auto key = resolver.value.ResolveReference(plugin, raw,
                ogc::OutOfRangeMasterPolicy::resolveToSource);
            return key && key.value ? runtime(*key.value) : 0;
        };
        struct Winner
        {
            std::uint32_t id;
            const ogc::ResolvedRecord* resolved;
            const ogc::PluginRecord* record;
        };
        std::unordered_map<std::uint32_t, std::vector<Winner>> byType;
        std::unordered_map<std::uint32_t, Winner> byId;
        for (const auto& winner : winners.value) {
            const auto& record = indexes[winner.pluginIndex].records[winner.recordIndex];
            if (winner.deleted) continue;
            const Winner entry{ runtime(winner.key), &winner, &record };
            byType[record.type].push_back(entry);
            byId.emplace(entry.id, entry);
        }
        const auto pluginOf = [&](const Winner& winner) {
            return paths[winner.resolved->pluginIndex].filename().string();
        };
        const auto left = [&](const Winner& winner, const std::string& why) {
            if (!skip) return;
            char what[16];
            const auto type = winner.record->type;
            std::snprintf(what, sizeof what, "%c%c%c%c %08X", char(type), char(type >> 8),
                char(type >> 16), char(type >> 24), unsigned(winner.id));
            skip(pluginOf(winner), what, why);
        };
        const auto fields = [&](const Winner& winner) -> std::optional<Fields> {
            try {
                return Fields(files[winner.resolved->pluginIndex], *winner.record);
            } catch (const std::runtime_error& error) {
                left(winner, error.what());
                return std::nullopt;
            }
        };

        struct Space
        {
            std::uint32_t formId;
            float water;
            std::uint32_t land;  // the worldspace whose land it has
            std::uint8_t flags;
            float noLand;
        };
        std::unordered_map<std::uint32_t, std::uint32_t> parents;
        std::map<std::string, Space> spaces;
        for (const auto& winner : byType[Tag("WRLD")]) {
            const auto data = fields(winner);
            if (!data) continue;
            const auto name = data->Text(Tag("EDID"));
            if (game.rules.landOfParent) {
                parents[winner.id] = resolve(winner.resolved->pluginIndex,
                    data->Value<std::uint32_t>(Tag("WNAM")).value_or(0));
            }
            if (worldspace.empty() || Lower(name) == Lower(worldspace)) {
                spaces.insert_or_assign(name,
                    Space{ winner.id, data->Value<float>(Tag("DNAM"), 4).value_or(0.0f), winner.id,
                        data->Value<std::uint8_t>(Tag("DATA")).value_or(0),
                        // Oblivion has no such field: as in the Unofficial Oblivion Patch.
                        game.landLod == LandLod::nested ? data->Value<float>(Tag("DNAM")).value_or(-2048.0f) : -2048.0f });
            }
        }
        const auto landOf = [&](std::uint32_t space) {
            for (int hop = 0; hop < 16; ++hop) {
                const auto parent = parents.find(space);
                if (parent == parents.end() || parent->second == 0) break;
                space = parent->second;
            }
            return space;
        };
        if (spaces.empty()) Fail("no worldspace named " + worldspace);
        for (auto& [name, space] : spaces) space.land = landOf(space.formId);

        for (const auto& winner : byType[Tag("GRAS")]) {
            const auto data = fields(winner);
            if (!data) continue;
            auto grass = ogc::DecodeGrassRecord(data->Payload(), *winner.record);
            if (!grass) {
                left(winner, grass.error);
                continue;
            }
            if (grass.value.model.size() >= sizeof GrassEntry::model) {
                left(winner, "model path too long: " + grass.value.model);
                continue;
            }
            std::uint64_t key = 0xCBF29CE484222325u;
            for (const char c : Lower(winner.resolved->key.plugin)) {
                key = (key ^ std::uint8_t(c)) * 0x100000001B3u;
            }
            key = (key ^ winner.resolved->key.localId) * 0x100000001B3u;
            common.grasses.emplace(winner.id, Grass{ std::move(grass.value), key });
        }
        for (const auto& winner : byType[Tag("LTEX")]) {
            const auto data = fields(winner);
            if (!data) continue;
            const auto texture = ogc::DecodeLandscapeTextureRecord(data->Payload(), *winner.record);
            if (!texture) {
                left(winner, texture.error);
                continue;
            }
            if (!texture.value.texture.empty()) {
                common.texturePaths[winner.id] = "landscape\\" + texture.value.texture;
            } else if (const auto set = byId.find(resolve(winner.resolved->pluginIndex,
                           data->Value<std::uint32_t>(Tag("TNAM")).value_or(0)));
                (game.landLod == LandLod::nested || game.rules.distantModels) && set != byId.end() &&
                set->second.record->type == Tag("TXST")) {
                // Since Fallout 3 it names a set of textures. In Fallout 4 that can name a material.
                if (const auto textures = fields(set->second)) {
                    const auto material = game.rules.distantModels ? textures->Text(Tag("MNAM")) : std::string{};
                    common.texturePaths[winner.id] = Lower(material.empty() ? textures->Text(Tag("TX00")) : material);
                }
            }
            auto& list = common.textureGrasses[winner.id];
            for (const auto raw : texture.value.grasses) {
                list.push_back(resolve(winner.resolved->pluginIndex, raw));
            }
        }

        std::set<std::uint32_t> wanted;
        for (const auto& [name, space] : spaces) wanted.insert(space.formId);
        std::map<std::uint32_t, std::uint32_t> cityOf;  // worldspace -> the one it is a part of
        if (game.landLod == LandLod::one) {
            for (const auto& [id, parent] : parents) {
                const auto land = landOf(id);
                if (land != id && wanted.contains(land)) cityOf[id] = land;
            }
            for (const auto& [id, land] : cityOf) wanted.insert(id);
        }
        if (game.landLod == LandLod::nested) {
            // On land of their own, at another place: see CityInPlace.
            for (const auto& winner : byType[Tag("WRLD")]) {
                const auto data = fields(winner);
                const auto parent = data ? resolve(winner.resolved->pluginIndex, data->Value<std::uint32_t>(Tag("WNAM")).value_or(0)) : 0;
                if (parent != 0 && parent != winner.id && wanted.contains(parent)) {
                    cityOf[winner.id] = parent;
                    common.cityNames[winner.id] = data->Text(Tag("EDID"));
                }
            }
            for (const auto& [id, land] : cityOf) wanted.insert(id);
        }
        if (game.rules.settlements) {
            // What a recipe makes: an object, or a list of them, which can hold lists.
            const auto add = [&](const auto& self, std::uint32_t id, int depth) -> void {
                const auto found = byId.find(id);
                if (found == byId.end() || common.buildables.contains(id)) return;
                const auto type = found->second.record->type;
                const auto placeable = { Tag("STAT"), Tag("MSTT"), Tag("SCOL"), Tag("FURN"), Tag("CONT"), Tag("ACTI"),
                    Tag("DOOR"), Tag("FLOR"), Tag("LIGH"), Tag("TERM"), Tag("MISC") };
                const bool list = type == Tag("FLST");
                if ((!list && std::ranges::find(placeable, type) == placeable.end()) || (list && depth == 8)) return;
                const auto data = fields(found->second);
                if (!data) return;
                if (!list) {
                    if (auto model = Lower(data->Text(Tag("MODL"))); !model.empty()) {
                        common.buildables.emplace(id, std::move(model));
                    }
                    return;
                }
                for (const auto raw : data->All(Tag("LNAM"))) {
                    self(self, resolve(found->second.resolved->pluginIndex, raw), depth + 1);
                }
            };
            for (const auto& winner : byType[Tag("COBJ")]) {
                if (const auto data = fields(winner)) {
                    add(add, resolve(winner.resolved->pluginIndex,
                        data->Value<std::uint32_t>(Tag("CNAM")).value_or(0)), 0);
                }
            }
        }
        std::uint32_t groupKeyword = 0;
        if (game.rules.distantModels) {
            auto distant = std::make_shared<DistantRecords>();
            const auto value = [](std::span<const std::byte> data, std::size_t offset, auto& into) {
                if (data.size() < offset + sizeof into) return false;
                std::memcpy(&into, data.data() + offset, sizeof into);
                return true;
            };
            for (const auto type : { Tag("STAT"), Tag("SCOL"), Tag("MSTT"), Tag("ACTI"), Tag("TREE"), Tag("FLOR"), Tag("FURN"), Tag("DOOR"), Tag("CONT") }) {
                for (const auto& winner : byType[type]) {
                    const auto data = fields(winner);
                    if (!data) continue;
                    const auto plugin = winner.resolved->pluginIndex;
                    DistantBase base;
                    base.type = type;
                    base.name = data->Text(Tag("EDID"));
                    base.model = Lower(data->Text(Tag("MODL")));
                    base.materials = resolve(plugin, data->Value<std::uint32_t>(Tag("MODS")).value_or(0));
                    base.palette = data->Value<float>(Tag("MODC"));
                    base.distant = (winner.record->flags & 0x8000u) != 0;
                    base.marker = (winner.record->flags & 0x800004u) != 0;
                    constexpr std::size_t kPath = 260;
                    if (const auto list = data->Find(Tag("MNAM")); list && list->size() >= kPath * base.models.size()) {
                        for (std::size_t i = 0; i < base.models.size(); ++i) base.models[i] = Lower(Fields::Text(list->subspan(i * kPath, kPath)));
                    }
                    data->Each([&](std::uint32_t field, std::span<const std::byte> bytes) {
                        if (type != Tag("SCOL")) return;
                        std::uint32_t id = 0;
                        if (field == Tag("ONAM") && value(bytes, 0, id)) base.parts.push_back({ resolve(plugin, id), {} });
                        if (field != Tag("DATA") || base.parts.empty()) return;
                        for (std::size_t at = 0; at + 28 <= bytes.size(); at += 28) value(bytes, at, base.parts.back().places.emplace_back());
                    });
                    distant->bases.emplace(winner.id, std::move(base));
                }
            }
            for (const auto& winner : byType[Tag("MSWP")]) {
                const auto data = fields(winner);
                if (!data) continue;
                auto& list = distant->swaps[winner.id];
                data->Each([&](std::uint32_t field, std::span<const std::byte> bytes) {
                    if (field == Tag("BNAM")) list.push_back({ Lower(Fields::Text(bytes)), {}, {} });
                    if (list.empty()) return;
                    if (field == Tag("SNAM")) list.back().to = Lower(Fields::Text(bytes));
                    if (float row = 0; field == Tag("CNAM") && value(bytes, 0, row)) list.back().palette = row;
                });
            }
            for (const auto& winner : byType[Tag("KYWD")]) {
                const auto data = fields(winner);
                if (data && data->Text(Tag("EDID")) == "MultirefLOD") groupKeyword = winner.id;
            }
            common.distant = std::move(distant);
        }
        const auto worldOf = [&](const Winner& winner) {
            return resolve(winner.resolved->pluginIndex, winner.record->worldspaceFormId);
        };

        // References. One with an enable parent starts as its parent does.
        struct Reference
        {
            ogc::PlacedReferenceRecord record;
            std::uint32_t base, parent;
            bool opposite;
            std::uint32_t world;  // 0: not an object in a worldspace
            bool distant, important, mastered;
            bool toggles;  // the distant models of what it is the enable parent of
            std::uint32_t materials, group;
        };
        constexpr std::uint32_t visibleWhenDistant = 0x8000, highPriority = 0x10000;
        std::map<std::uint32_t, Reference> references;
        std::set<std::uint32_t> distantBases;
        for (const auto type : { Tag("REFR"), Tag("ACHR"), Tag("ACRE") }) {
            for (const auto& winner : byType[type]) {
                const auto data = fields(winner);
                if (!data) continue;
                const auto plugin = winner.resolved->pluginIndex;
                Reference reference{ {}, 0, resolve(plugin, data->Value<std::uint32_t>(Tag("XESP")).value_or(0)),
                    (data->Value<std::uint8_t>(Tag("XESP"), 4).value_or(0) & 1) != 0, 0,
                    (winner.record->flags & visibleWhenDistant) != 0, (winner.record->flags & highPriority) != 0,
                    !headers[plugin].masters.empty(), (winner.record->flags & 0x100u) != 0,
                    game.rules.distantModels ? resolve(plugin, data->Value<std::uint32_t>(Tag("XMSP")).value_or(0)) : 0, 0 };
                if (groupKeyword != 0) {
                    data->Each([&](std::uint32_t field, std::span<const std::byte> bytes) {
                        std::array<std::uint32_t, 2> link{};  // keyword and reference
                        if (field != Tag("XLKR") || bytes.size() < sizeof link) return;
                        std::memcpy(link.data(), bytes.data(), sizeof link);
                        if (resolve(plugin, link[0]) == groupKeyword) reference.group = resolve(plugin, link[1]);
                    });
                }
                if (reference.distant) distantBases.insert(resolve(plugin, data->Value<std::uint32_t>(Tag("NAME")).value_or(0)));
                reference.record.initiallyDisabled = (winner.record->flags & 0x800u) != 0;
                if (type == Tag("REFR") && wanted.contains(worldOf(winner))) {
                    auto record = ogc::DecodePlacedReferenceRecord(data->Payload(), *winner.record);
                    if (!record) {
                        left(winner, record.error);
                    } else {
                        reference.world = worldOf(winner);
                        reference.record = std::move(record.value);
                        reference.base = resolve(plugin, reference.record.baseFormId.value_or(0));
                    }
                }
                references.emplace(winner.id, std::move(reference));
            }
        }
        const auto enabled = [&](std::uint32_t id) {
            bool invert = false;
            for (int hop = 0; hop < 64; ++hop) {
                const auto found = references.find(id);
                if (found == references.end()) return !invert;  // the player, or missing
                const auto& reference = found->second;
                if (reference.parent == 0) {
                    return reference.record.initiallyDisabled == invert;
                }
                invert ^= reference.opposite;
                id = reference.parent;
            }
            return !invert;
        };
        std::unordered_map<std::uint32_t, std::string> models;
        if (game.landLod == LandLod::nested) {
            for (const auto type : { Tag("TREE"), Tag("STAT"), Tag("ACTI") }) {
                for (const auto& winner : byType[type]) {
                    const bool marked = (winner.record->flags & 0x40u) != 0;
                    const auto data = marked ? fields(winner) : std::nullopt;
                    if (!data) continue;
                    auto& tree = common.distantTrees[winner.id];
                    tree = { Lower(data->Text(Tag("MODL"))), Lower(winner.resolved->key.plugin), winner.resolved->key.localId, 0, 0 };
                    if (type != Tag("TREE")) continue;
                    tree.width = data->Value<float>(Tag("BNAM")).value_or(0.0f);
                    tree.height = data->Value<float>(Tag("BNAM"), 4).value_or(0.0f);
                }
            }
        }
        const auto waterColor = [&](std::uint32_t id, int sky) -> std::optional<std::array<std::uint8_t, 3>> {
            const auto type = byId.find(id);
            const auto water = type == byId.end() || type->second.record->type != Tag("WATR") ? std::nullopt : fields(type->second);
            if (!water) return std::nullopt;
            // Its colour where deep with some of where it is shallow and of the sky, as measured
            // at the ponds of Quarry Junction. A lake is mostly seen as the game's distant water,
            // which has more of the sky: measured at Spring Mountain Ranch.
            constexpr std::array<int, 3> kSky{ 128, 160, 176 };
            std::array<std::uint8_t, 3> color{};
            for (std::size_t c = 0; c < 3; ++c) {
                color[c] = std::uint8_t((water->Value<std::uint8_t>(Tag("DNAM"), 40 + c).value_or(0) +
                    water->Value<std::uint8_t>(Tag("DNAM"), 44 + c).value_or(0) * (7 - sky) + kSky[c] * sky) / 8);
            }
            return color;
        };
        if (game.landLod == LandLod::nested) {
            for (const auto& winner : byType[Tag("PWAT")]) {
                const auto data = fields(winner);
                const auto color = data ?
                    waterColor(resolve(winner.resolved->pluginIndex, data->Value<std::uint32_t>(Tag("DNAM"), 4).value_or(0)), 1) : std::nullopt;
                if (color) common.waterColors[winner.id] = *color;
            }
        }
        if (game.landLod == LandLod::one) {
            for (const auto& winner : byType[Tag("TREE")]) {
                const auto data = fields(winner);
                if (data) common.treeSizes[winner.id] = data->Value<float>(Tag("BNAM"), 4).value_or(0.0f);
            }
            std::map<std::string, std::uint32_t> free;
            std::set<std::string> taken;
            for (const auto type : { Tag("STAT"), Tag("ACTI"), Tag("DOOR"), Tag("CONT"), Tag("FURN"), Tag("MISC"),
                     Tag("WEAP"), Tag("INGR"), Tag("FLOR"), Tag("ALCH"), Tag("APPA"), Tag("BOOK") }) {
                for (const auto& winner : byType[type]) {
                    const auto data = fields(winner);
                    if (!data) continue;
                    // Some write the same file in different ways.
                    std::string model;
                    for (const char c : Lower(data->Text(Tag("MODL")))) {
                        const char next = c == '/' ? '\\' : c;
                        if (next != '\\' || (!model.empty() && model.back() != '\\')) model += next;
                    }
                    if (model.starts_with("meshes\\")) model.erase(0, 7);
                    if (!model.ends_with(".nif")) continue;
                    if (distantBases.contains(winner.id)) taken.insert(model);
                    // Only of the first plugin, the game's: its FormIDs never change.
                    if (winner.id >> 24 != 0) continue;
                    const auto [found, added] = free.emplace(model, winner.id);
                    if (!added) found->second = std::min(found->second, winner.id);
                }
            }
            for (const auto& [model, id] : free) {
                if (!taken.contains(model)) common.standIns.emplace_back(id, model);
            }
            std::sort(common.standIns.begin(), common.standIns.end());
        }

        // Once by worldspace, not every record again for each of them.
        std::unordered_map<std::uint32_t, std::vector<const Winner*>> landsOf, cellsOf;
        for (const auto& winner : byType[Tag("LAND")]) landsOf[worldOf(winner)].push_back(&winner);
        for (const auto& winner : byType[Tag("CELL")]) cellsOf[worldOf(winner)].push_back(&winner);
        std::unordered_map<std::uint32_t, std::vector<const std::pair<const std::uint32_t, Reference>*>> referencesOf;
        for (const auto& entry : references) {
            const auto of = entry.second.world;
            if (of == 0) continue;
            referencesOf[of].push_back(&entry);
            if (const auto city = cityOf.find(of); city != cityOf.end()) referencesOf[city->second].push_back(&entry);
        }

        std::vector<const std::pair<const std::string, Space>*> order;
        for (const auto& entry : spaces) order.push_back(&entry);
        // The largest needs the most memory: last, when the plugins are no longer needed.
        if (game.rules.distantModels) {
            std::stable_sort(order.begin(), order.end(), [&](const auto* a, const auto* b) {
                return referencesOf[a->second.formId].size() < referencesOf[b->second.formId].size();
            });
        }
        for (const auto* which : order) {
            const auto& [name, space] = *which;
            World world = common;
            world.formId = space.formId;
            world.name = name;
            world.flags = space.flags;
            world.noLand = space.noLand;
            world.ownLand = space.land == space.formId;
            // On the land of a parent: the cells this worldspace has itself, and two
            // around them, which the game loads with them (uGridsToLoad 5).
            std::map<CellCoordinates, float> ownWater;
            std::set<CellCoordinates> near;
            if (space.land != space.formId) {
                for (const auto* cellWinner : cellsOf[space.formId]) {
                    const auto& winner = *cellWinner;
                    constexpr std::uint32_t persistent = 0x400;
                    if ((winner.record->flags & persistent) || worldOf(winner) != space.formId) continue;
                    const auto data = fields(winner);
                    if (!data) continue;
                    const auto x = data->Value<std::int32_t>(Tag("XCLC"));
                    const auto y = data->Value<std::int32_t>(Tag("XCLC"), 4);
                    if (!x || !y) continue;
                    ownWater[{ *y, *x }] = data->Value<float>(Tag("XCLW")).value_or(0.0f);
                    for (int cell = 0; cell < 25; ++cell) near.insert({ *y + cell / 5 - 2, *x + cell % 5 - 2 });
                }
            }
            for (const auto* landWinner : landsOf[space.land]) {
                const auto& winner = *landWinner;
                if (worldOf(winner) != space.land) continue;
                const auto cell = byId.find(
                    resolve(winner.resolved->pluginIndex, winner.record->cellFormId));
                if (cell == byId.end() || cell->second.record->type != Tag("CELL")) {
                    ++world.notes["LAND without a CELL"];
                    continue;
                }
                const auto cellData = fields(cell->second);
                if (!cellData) continue;
                const auto x = cellData->Value<std::int32_t>(Tag("XCLC"));
                const auto y = cellData->Value<std::int32_t>(Tag("XCLC"), 4);
                if (space.land != space.formId && (!x || !y || !near.contains({ *y, *x }))) continue;
                const auto landData = fields(winner);
                if (!landData) continue;
                auto record = ogc::DecodeLandscapeRecord(landData->Payload(), *winner.record);
                if (!record) {
                    left(winner, record.error);
                    continue;
                }
                if (!x || !y) {
                    ++world.notes["CELL without coordinates"];
                    continue;
                }
                const auto heights = ogc::ReconstructLandscapeHeights(record.value);
                if (!heights || !record.value.normals) {
                    ++world.notes["LAND without heights or normals"];
                    continue;
                }
                Land land;
                land.plugin = pluginOf(winner);
                land.hiddenQuadrants = cellData->Value<std::uint8_t>(Tag("XCLC"), 8).value_or(0) & 15;
                land.heights = heights.value;
                land.normals = *record.value.normals;
                if (record.value.colors) {
                    land.colors = *record.value.colors;
                } else {
                    land.colors.fill(255);
                }
                const auto running = [&](std::uint32_t raw) {
                    return resolve(winner.resolved->pluginIndex, raw);
                };
                if (game.rules.keepLandRecord) {
                    for (auto& layer : record.value.layers) layer.textureFormId = running(layer.textureFormId);
                    record.value.formId = winner.id;
                    land.record = std::make_shared<const ogc::LandscapeRecord>(std::move(record.value));
                } else {
                    FillTextures(land, record.value, game.rules, running, world.notes);
                }
                if (game.rules.waterOnlyOverLand) {
                    // Oblivion's TES::LoadGridCell: a cell has water if its lowest
                    // land is below its water height, which is 0 when not given.
                    float water = cellData->Value<float>(Tag("XCLW")).value_or(0.0f);
                    if (space.land != space.formId) {
                        const auto own = ownWater.find({ *y, *x });
                        water = own == ownWater.end() ? 0.0f : own->second;
                    }
                    const bool wet = *std::min_element(land.heights.begin(), land.heights.end()) < water;
                    land.water = wet ? water : -std::numeric_limits<float>::max();
                    world.lands.insert_or_assign({ *y, *x }, std::move(land));
                    continue;
                }
                // TESObjectCELL::GetWaterHeight: no water, the cell's own, the world's.
                constexpr float none = std::numeric_limits<float>::max();
                land.water = -none;
                if (cellData->Value<std::uint8_t>(Tag("DATA")).value_or(0) & 2) {
                    const auto own = cellData->Value<float>(Tag("XCLW")).value_or(none);
                    land.water = own < game.rules.worldWaterFrom ? own : space.water;
                    if (own < game.rules.worldWaterFrom && game.landLod == LandLod::nested) {
                        constexpr std::uint32_t kDefaultWater = 0x18;  // the game's, where a cell names none
                        const auto type = cellData->Value<std::uint32_t>(Tag("XCWT"));
                        const auto color = waterColor(type ? resolve(cell->second.resolved->pluginIndex, *type) : kDefaultWater, 2);
                        if (color) world.lakeColors[{ *y, *x }] = *color;
                    }
                }
                world.lands.insert_or_assign({ *y, *x }, std::move(land));
            }

            for (const auto* entry : referencesOf[space.formId]) {
                const auto& [id, reference] = *entry;
                const auto city = cityOf.find(reference.world);
                const bool inCity = city != cityOf.end() && city->second == space.formId;
                if (reference.world != space.formId && !inCity) continue;
                const auto base = byId.find(reference.base);
                if (base == byId.end()) {
                    if (!inCity) ++world.notes["reference without a base object"];
                    continue;
                }
                std::uint32_t toggle = 0;
                if (game.rules.distantModels && !reference.opposite && base->second.record->type != Tag("LIGH")) {
                    const auto parent = references.find(reference.parent);
                    if (parent != references.end() && parent->second.toggles) toggle = reference.parent;
                }
                if (toggle == 0 && !enabled(id)) {
                    if (!inCity) ++world.notes["reference disabled at the start"];
                    continue;
                }
                auto model = models.find(reference.base);
                if (model == models.end()) {
                    const auto data = fields(base->second);
                    const bool path = !(game.rules.armorModelIsForm &&
                        base->second.record->type == Tag("ARMO"));
                    model = models.emplace(reference.base,
                        data && path ? Lower(data->Text(Tag("MODL"))) : std::string{}).first;
                }
                if (model->second.empty()) continue;  // sounds, markers, texture sets
                const auto& place = *reference.record.transform;
                (inCity ? world.cities[reference.world] : world.objects).push_back({ id, base->second.record->type, model->second,
                    place.position, place.rotationRadians, reference.record.declaredScale, reference.base,
                    reference.distant, reference.important, reference.parent != 0, reference.mastered });
                auto& object = (inCity ? world.cities[reference.world] : world.objects).back();
                object.materials = reference.materials;
                object.toggle = toggle;
                if (const auto group = references.find(reference.group); reference.group != 0 && group != references.end()) {
                    object.group = group->second.base;
                }
            }
            const bool withCities = game.landLod == LandLod::nested && std::any_of(cityOf.begin(), cityOf.end(),
                [&](const auto& city) { return city.second == space.formId; });
            for (const auto& winner : withCities ? byType[Tag("NAVM")] : std::vector<Winner>{}) {
                if (worldOf(winner) != space.formId) continue;
                const auto data = fields(winner);
                const auto points = data ? data->Find(Tag("NVVX")) : std::nullopt;
                const auto triangles = data ? data->Find(Tag("NVTR")) : std::nullopt;
                if (!points || !triangles) continue;
                for (std::size_t at = 0; at + 16 <= triangles->size(); at += 16) {
                    std::array<std::array<float, 2>, 3> triangle{};
                    bool good = true;
                    for (std::size_t k = 0; k < 3; ++k) {
                        std::uint16_t point;
                        std::memcpy(&point, triangles->data() + at + k * 2, sizeof point);
                        good &= (std::size_t(point) + 1) * 12 <= points->size();
                        if (good) std::memcpy(triangle[k].data(), points->data() + std::size_t(point) * 12, 8);
                    }
                    if (good) world.walkable.push_back(triangle);
                }
            }
            if (which == order.back()) {
                files = {};
                indexes = {};
                winners.value = {};
                byType = {};
                byId = {};
                references = {};
                referencesOf = {};
                landsOf = {};
                cellsOf = {};
                common = {};
                ReturnMemory();
            }
            use(std::move(world));
        }
    }
}
