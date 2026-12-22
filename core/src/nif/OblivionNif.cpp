// The blocks of Oblivion's NIF files (10.0.1.0 to 20.0.0.5). These files do not
// store block sizes, so every block has to be measured to find the next one. A
// wrong size anywhere makes the file end in the wrong place, which is an error.
// The layouts are those of nif.xml 0.9.1.0 (NifTools).
#include "ogc/nif/NifBlockDirectory.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <unordered_map>

namespace ogc
{
    namespace
    {
        constexpr std::uint32_t V(unsigned a, unsigned b, unsigned c, unsigned d)
        {
            return a << 24 | b << 16 | c << 8 | d;
        }

        class Walk
        {
        public:
            Walk(std::span<const std::byte> bytes, std::size_t at) : bytes_(bytes), at_(at) {}

            std::uint32_t version{}, stream{};

            // 10.0.1.0 and 10.0.1.2; most of the grass models are.
            bool Old() const { return version < V(10, 1, 0, 0); }

            bool Good() const { return good_; }
            std::size_t At() const { return at_; }

            void Skip(std::uint64_t size)
            {
                if (!good_ || size > bytes_.size() - at_) {
                    good_ = false;
                } else {
                    at_ += std::size_t(size);
                }
            }

            template <class T>
            T Read()
            {
                T value{};
                const auto from = at_;
                Skip(sizeof value);
                if (good_) std::memcpy(&value, bytes_.data() + from, sizeof value);
                return value;
            }

            std::uint8_t Byte() { return Read<std::uint8_t>(); }
            std::uint16_t Short() { return Read<std::uint16_t>(); }
            std::uint32_t Int() { return Read<std::uint32_t>(); }
            void String() { Skip(Int()); }
            // A count and that many items.
            void Array(std::uint64_t size) { Skip(Int() * size); }
            void References() { Array(4); }

            std::string Text(std::size_t size)
            {
                const auto from = at_;
                Skip(size);
                return good_ ? std::string(reinterpret_cast<const char*>(bytes_.data() + from), size) :
                               std::string{};
            }

        private:
            std::span<const std::byte> bytes_;
            std::size_t at_{};
            bool good_{ true };
        };

        using Measure = void (*)(Walk&);

        void Named(Walk& w)  // NiObjectNET: name, extra data, controller
        {
            w.String();
            w.References();
            w.Skip(4);
        }

        void Object(Walk& w)  // NiAVObject
        {
            Named(w);
            w.Skip(2 + 52);
            w.References();
            w.Skip(4);
        }

        void Node(Walk& w)
        {
            Object(w);
            w.References();
            w.References();
        }

        void Light(Walk& w)
        {
            Object(w);
            if (w.version >= V(10, 1, 0, 106)) w.Skip(1);
            if (!w.Old()) w.References();
            w.Skip(40);
        }

        void Texture(Walk& w)  // TexDesc
        {
            w.Skip(w.version <= V(10, 4, 0, 1) ? 20 : 16);
            if (!w.Old() && w.Byte()) w.Skip(32);
        }

        void Texturing(Walk& w)
        {
            Named(w);
            w.Skip(w.Old() ? 6 : 4);
            const auto count = w.Int();
            for (std::uint32_t slot = 0; slot < 10 && w.Good(); ++slot) {
                // The first five are always there; decals only as far as counted.
                if (slot >= 5 && count <= slot) break;
                if (!w.Byte()) continue;
                Texture(w);
                if (slot == 5) w.Skip(24);  // bump map
            }
            for (auto shaders = w.Int(); shaders > 0 && w.Good(); --shaders) {
                if (w.Byte()) {
                    Texture(w);
                    w.Skip(4);
                }
            }
        }

        void SourceTexture(Walk& w)
        {
            Named(w);
            const bool external = w.Byte() != 0;
            if (!w.Old()) {
                w.String();
                w.Skip(4);
            } else if (external) {
                w.String();
            } else if (w.Byte() == 1) {
                w.Skip(4);
            }
            w.Skip(12 + 1);
            if (w.version >= V(10, 1, 0, 103)) w.Skip(1);
        }

        std::uint64_t GeometryData(Walk& w)  // returns the vertex count
        {
            if (w.version >= V(10, 1, 0, 114)) w.Skip(4);
            const std::uint64_t count = w.Short();
            if (!w.Old()) w.Skip(2);
            if (w.Byte()) w.Skip(12 * count);
            const auto flags = w.Short();
            if (w.Byte()) w.Skip(!w.Old() && (flags & 0x1000u) ? 36 * count : 12 * count);
            w.Skip(16);
            if (w.Byte()) w.Skip(16 * count);
            w.Skip((flags & 63u) * 8 * count + 2);
            if (w.version >= V(20, 0, 0, 4)) w.Skip(4);
            return count;
        }

        void Strips(Walk& w, std::uint32_t count, bool always)  // lengths, "has", points
        {
            std::uint64_t points = 0;
            for (std::uint32_t i = 0; i < count && w.Good(); ++i) points += w.Short();
            if (always || w.Byte()) w.Skip(2 * points);
        }

        void StripsData(Walk& w)
        {
            GeometryData(w);
            w.Skip(2);
            Strips(w, w.Short(), w.Old());
        }

        void ShapeData(Walk& w)
        {
            GeometryData(w);
            const std::uint64_t triangles = w.Short();
            w.Skip(4);
            if (w.Old() || w.Byte()) w.Skip(6 * triangles);
            for (auto groups = w.Short(); groups > 0 && w.Good(); --groups) w.Skip(2ull * w.Short());
        }

        void Geometry(Walk& w)  // NiTriShape, NiTriStrips
        {
            Object(w);
            w.Skip(8);
            if (w.Byte()) {
                w.String();
                w.Skip(4);
            }
        }

        void ParticleSystem(Walk& w)
        {
            Geometry(w);
            w.Skip(1);
            w.References();
        }

        void ParticleData(Walk& w)
        {
            const auto count = GeometryData(w);
            const auto optional = [&](std::uint64_t size) {
                if (w.Byte()) w.Skip(size * count);
            };
            optional(4);  // radii
            w.Skip(2);
            optional(4);   // sizes
            optional(16);  // rotations
            if (w.version >= V(20, 0, 0, 4)) {
                optional(4);
                optional(12);
            }
            w.Skip((w.version <= V(10, 4, 0, 1) ? 40 : 28) * count);
            if (w.version >= V(20, 0, 0, 2)) optional(4);
            w.Skip(4);
        }

        void SkinPartition(Walk& w)
        {
            for (auto parts = w.Int(); parts > 0 && w.Good(); --parts) {
                const std::uint64_t vertices = w.Short(), triangles = w.Short(), bones = w.Short();
                const auto strips = w.Short();
                const std::uint64_t weights = w.Short();
                w.Skip(2 * bones);
                if (w.Old() || w.Byte()) w.Skip(2 * vertices);
                if (w.Old() || w.Byte()) w.Skip(4 * vertices * weights);
                if (strips != 0) {
                    Strips(w, strips, w.Old());
                } else if (w.Old() || w.Byte()) {
                    w.Skip(6 * triangles);
                }
                if (w.Byte()) w.Skip(vertices * weights);
            }
        }

        void SkinData(Walk& w)
        {
            w.Skip(52);
            const auto bones = w.Int();
            if (w.Old()) w.Skip(4);  // the partition, later in NiSkinInstance
            const bool weighted = w.Byte() != 0;
            for (std::uint32_t i = 0; i < bones && w.Good(); ++i) {
                w.Skip(68);
                const std::uint64_t vertices = w.Short();
                if (weighted) w.Skip(6 * vertices);
            }
        }

        template <int Size>
        void Keys(Walk& w)  // KeyGroup
        {
            const std::uint64_t count = w.Int();
            if (count == 0) return;
            const auto type = w.Int();
            w.Skip(count * (4 + Size + (type == 2 ? 2 * Size : type == 3 ? 12 : 0)));
        }

        void TransformKeys(Walk& w)
        {
            const std::uint64_t count = w.Int();
            if (count != 0) {
                const auto type = w.Int();
                if (type == 4) {
                    if (w.Old()) w.Skip(4);
                    for (int axis = 0; axis < 3; ++axis) Keys<4>(w);
                } else {
                    w.Skip(count * (type == 3 ? 32 : 20));
                }
            }
            Keys<12>(w);
            Keys<4>(w);
        }

        void Morphs(Walk& w)
        {
            const auto morphs = w.Int();
            const std::uint64_t vertices = w.Int();
            w.Skip(1);
            for (std::uint32_t i = 0; i < morphs && w.Good(); ++i) {
                if (w.version >= V(10, 1, 0, 106)) w.String();
                if (w.version >= V(10, 1, 0, 104) && w.stream < 10) w.Skip(4);
                w.Skip(12 * vertices);
            }
        }

        void Sequence(Walk& w)
        {
            w.String();
            const auto blocks = w.Int();
            w.Skip(4);
            for (std::uint32_t i = 0; i < blocks && w.Good(); ++i) {
                w.Skip(8);
                if (w.version <= V(10, 1, 0, 110)) w.Skip(6);
                w.Skip(1);
                if (w.version <= V(10, 1, 0, 113)) {
                    for (int name = 0; name < 5; ++name) w.String();
                } else {
                    w.Skip(24);
                }
            }
            w.Skip(4 + 4 + 4 + 4);  // weight, text keys, cycle, frequency
            if (w.version <= V(10, 4, 0, 1)) w.Skip(4);
            w.Skip(8);
            if (w.version == V(10, 1, 0, 106)) w.Skip(1);
            w.Skip(4);
            w.String();
            if (w.version >= V(10, 1, 0, 113)) w.Skip(4);
        }

        constexpr std::uint64_t kController = 26;

        void Interpolated(Walk& w)  // NiSingleInterpController
        {
            w.Skip(kController + 4);
            if (w.version >= V(10, 1, 0, 104) && w.version <= V(10, 1, 0, 108)) w.Skip(1);
        }

        void ModifierController(Walk& w)
        {
            Interpolated(w);
            w.String();
        }

        void Blend(Walk& w)  // NiBlendInterpolator
        {
            if (w.version >= V(10, 1, 0, 112)) {
                const auto flags = w.Byte();
                const std::uint64_t items = w.Byte();
                w.Skip(4);
                if (!(flags & 1u)) w.Skip(20 + 17 * items);
            } else {  // 10.1.0.106
                const std::uint64_t items = w.Short();
                w.Skip(2 + 20 * items + 18);
            }
        }

        void Modifier(Walk& w)  // NiPSysModifier
        {
            w.String();
            w.Skip(9);
        }

        void Emitter(Walk& w)  // NiPSysEmitter
        {
            Modifier(w);
            w.Skip(w.version >= V(10, 4, 0, 1) ? 56 : 52);
        }

        void RigidBody(Walk& w)
        {
            w.Skip(w.Old() ? 204 : 228);
            w.References();
            w.Skip(4);
        }

        void MalleableConstraint(Walk& w)
        {
            w.Skip(16);
            const auto type = w.Int();
            w.Skip(16);
            switch (type) {
            case 0: w.Skip(32); break;
            case 1: w.Skip(80); break;
            case 2: w.Skip(124); break;
            case 6: w.Skip(140); break;
            case 7: w.Skip(120); break;
            case 8: w.Skip(36); break;
            default: w.Skip(std::numeric_limits<std::uint64_t>::max());
            }
            w.Skip(8);
        }

        template <int Size>
        void Fixed(Walk& w) { w.Skip(Size); }

        // A Havok shape with a material, which was 4 bytes longer.
        template <int Size>
        void Shape(Walk& w) { w.Skip(w.Old() ? Size + 4 : Size); }

        // A property that had 2 bytes of flags.
        template <int Size>
        void Flagged(Walk& w)
        {
            Named(w);
            w.Skip(w.Old() ? Size + 2 : Size);
        }

        // A block that begins as another does, with `Size` more bytes.
        template <Measure Base, int Size>
        void More(Walk& w)
        {
            Base(w);
            w.Skip(Size);
        }

        const std::unordered_map<std::string_view, Measure>& Measures()
        {
            static const std::unordered_map<std::string_view, Measure> measures{
                { "NiNode", Node },
                { "NiBillboardNode", More<Node, 2> },
                { "NiAmbientLight", Light },
                { "NiDirectionalLight", Light },
                { "NiPointLight", More<Light, 12> },
                { "NiSpotLight", More<Light, 20> },
                { "NiCamera", More<Object, 59> },
                { "NiTriShape", Geometry },
                { "NiTriStrips", Geometry },
                { "NiTriShapeData", ShapeData },
                { "NiTriStripsData", StripsData },
                { "NiParticleSystem", ParticleSystem },
                { "NiMeshParticleSystem", ParticleSystem },
                { "NiPSysData", ParticleData },
                { "NiMeshPSysData", [](Walk& w) {
                     ParticleData(w);
                     if (w.version >= V(10, 2, 0, 0)) {
                         w.Skip(5);
                         w.References();
                     }
                     w.Skip(4);
                 } },
                { "NiSkinInstance", [](Walk& w) {
                     w.Skip(w.Old() ? 8 : 12);
                     w.References();
                 } },
                { "NiSkinData", SkinData },
                { "NiSkinPartition", SkinPartition },
                // Properties
                { "NiMaterialProperty", Flagged<56> },
                { "NiTexturingProperty", Texturing },
                { "NiSourceTexture", SourceTexture },
                { "NiVertexColorProperty", More<Named, 10> },
                { "NiAlphaProperty", More<Named, 3> },
                { "NiStencilProperty", Flagged<29> },
                { "NiSpecularProperty", More<Named, 2> },
                { "NiDitherProperty", More<Named, 2> },
                { "NiShadeProperty", More<Named, 2> },
                { "NiWireframeProperty", More<Named, 2> },
                { "NiZBufferProperty", More<Named, 6> },
                { "NiFogProperty", More<Named, 18> },
                // Extra data
                { "NiStringExtraData", [](Walk& w) {
                     w.String();
                     w.String();
                 } },
                { "NiIntegerExtraData", More<[](Walk& w) { w.String(); }, 4> },
                { "NiFloatExtraData", More<[](Walk& w) { w.String(); }, 4> },
                { "BSXFlags", More<[](Walk& w) { w.String(); }, 4> },
                { "NiBooleanExtraData", More<[](Walk& w) { w.String(); }, 1> },
                { "BSBound", More<[](Walk& w) { w.String(); }, 24> },
                { "NiBinaryExtraData", [](Walk& w) {
                     w.String();
                     w.Array(1);
                 } },
                { "BSFurnitureMarker", [](Walk& w) {
                     w.String();
                     w.Array(16);
                 } },
                { "NiTextKeyExtraData", [](Walk& w) {
                     w.String();
                     for (auto keys = w.Int(); keys > 0 && w.Good(); --keys) {
                         w.Skip(4);
                         w.String();
                     }
                 } },
                // Havok
                { "bhkCollisionObject", Fixed<10> },
                { "bhkPCollisionObject", Fixed<10> },
                { "bhkSPCollisionObject", Fixed<10> },
                { "bhkBlendCollisionObject", [](Walk& w) { w.Skip(w.stream < 9 ? 26 : 18); } },
                { "bhkRigidBody", RigidBody },
                { "bhkRigidBodyT", RigidBody },
                { "bhkSimpleShapePhantom", Fixed<100> },
                { "bhkMoppBvTreeShape", [](Walk& w) {
                     w.Skip(20);
                     const std::uint64_t size = w.Int();
                     w.Skip(16 + size);
                 } },
                { "bhkNiTriStripsShape", [](Walk& w) {
                     w.Skip(w.Old() ? 36 : 48);
                     w.References();
                     w.References();
                 } },
                { "bhkPackedNiTriStripsShape", [](Walk& w) { w.Skip(12ull * w.Short() + 56); } },
                { "hkPackedNiTriStripsData", [](Walk& w) {
                     w.Array(20);
                     w.Array(12);
                 } },
                { "bhkListShape", [](Walk& w) {
                     w.References();
                     w.Skip(w.Old() ? 32 : 28);
                     w.References();
                 } },
                { "bhkConvexVerticesShape", [](Walk& w) {
                     w.Skip(w.Old() ? 36 : 32);
                     w.Array(16);
                     w.Array(16);
                 } },
                { "bhkMeshShape", [](Walk& w) {  // one old file
                     w.Skip(36);
                     w.Array(12);
                     w.Skip(12);
                     w.References();
                 } },
                { "bhkMultiSphereShape", [](Walk& w) {
                     w.Skip(16);
                     w.Array(16);
                 } },
                { "bhkBoxShape", Shape<32> },
                { "bhkSphereShape", Shape<8> },
                { "bhkCapsuleShape", Shape<48> },
                { "bhkConvexSweepShape", Shape<24> },
                { "bhkTransformShape", Shape<84> },
                { "bhkConvexTransformShape", Shape<84> },
                { "bhkLimitedHingeConstraint", Fixed<140> },
                { "bhkRagdollConstraint", Fixed<136> },
                { "bhkPrismaticConstraint", Fixed<156> },
                { "bhkHingeConstraint", Fixed<96> },
                { "bhkStiffSpringConstraint", Fixed<52> },
                { "bhkMalleableConstraint", MalleableConstraint },
                { "bhkBlendController", Fixed<kController + 4> },
                // Controllers
                { "NiControllerManager", [](Walk& w) {
                     w.Skip(kController + 1);
                     w.References();
                     w.Skip(4);
                 } },
                { "NiMultiTargetTransformController", [](Walk& w) {
                     w.Skip(kController);
                     if (w.version >= V(10, 1, 0, 104) && w.version <= V(10, 1, 0, 108)) w.Skip(1);
                     w.Skip(4ull * w.Short());
                 } },
                { "NiControllerSequence", Sequence },
                { "NiStringPalette", More<[](Walk& w) { w.String(); }, 4> },
                { "NiDefaultAVObjectPalette", [](Walk& w) {
                     w.Skip(4);
                     for (auto objects = w.Int(); objects > 0 && w.Good(); --objects) {
                         w.String();
                         w.Skip(4);
                     }
                 } },
                { "NiTransformController", Interpolated },
                { "NiVisController", Interpolated },
                { "NiAlphaController", Interpolated },
                { "BSKeyframeController", More<Interpolated, 4> },
                { "NiMaterialColorController", More<Interpolated, 2> },
                { "NiTextureTransformController", More<Interpolated, 9> },
                { "NiFlipController", [](Walk& w) {
                     Interpolated(w);
                     w.Skip(4);
                     w.References();
                 } },
                { "NiGeomMorpherController", [](Walk& w) {
                     w.Skip(kController);
                     if (w.version >= V(10, 1, 0, 104) && w.version <= V(10, 1, 0, 108)) w.Skip(1);
                     w.Skip(7);
                     if (w.version >= V(10, 1, 0, 106)) w.References();
                     if (w.version >= V(10, 2, 0, 0) && w.stream > 9) w.Array(4);
                 } },
                { "NiBSBoneLODController", [](Walk& w) {
                     w.Skip(kController + 4);
                     const auto levels = w.Int();
                     w.Skip(4);
                     for (std::uint32_t i = 0; i < levels && w.Good(); ++i) w.References();
                 } },
                { "NiPSysUpdateCtlr", Fixed<kController> },
                { "NiPSysResetOnLoopCtlr", Fixed<kController> },
                { "NiPSysEmitterCtlr", More<ModifierController, 4> },
                { "NiPSysModifierActiveCtlr", ModifierController },
                { "NiPSysEmitterSpeedCtlr", ModifierController },
                { "NiPSysEmitterInitialRadiusCtlr", ModifierController },
                { "NiPSysEmitterLifeSpanCtlr", ModifierController },
                { "NiPSysEmitterDeclinationCtlr", ModifierController },
                { "NiPSysEmitterDeclinationVarCtlr", ModifierController },
                { "NiPSysGravityStrengthCtlr", ModifierController },
                // Interpolators and keys
                { "NiTransformInterpolator", [](Walk& w) {
                     w.Skip(w.version <= V(10, 1, 0, 109) ? 39 : 36);
                 } },
                { "NiFloatInterpolator", Fixed<8> },
                { "NiBoolInterpolator", Fixed<5> },
                { "NiBoolTimelineInterpolator", Fixed<5> },
                { "NiPoint3Interpolator", Fixed<16> },
                { "NiPathInterpolator", Fixed<24> },
                { "NiBlendFloatInterpolator", More<Blend, 4> },
                { "NiBlendBoolInterpolator", More<Blend, 1> },
                { "NiBlendPoint3Interpolator", More<Blend, 12> },
                { "NiBlendTransformInterpolator", [](Walk& w) {
                     Blend(w);
                     if (w.version <= V(10, 1, 0, 109)) w.Skip(35);
                 } },
                { "NiTransformData", TransformKeys },
                { "NiKeyframeData", TransformKeys },
                { "NiFloatData", Keys<4> },
                { "NiBoolData", Keys<1> },
                { "NiPosData", Keys<12> },
                { "NiColorData", Keys<16> },
                { "NiMorphData", Morphs },
                // Particles
                { "NiPSysAgeDeathModifier", More<Modifier, 5> },
                { "NiPSysBoundUpdateModifier", More<Modifier, 2> },
                { "NiPSysPositionModifier", Modifier },
                { "NiPSysSpawnModifier", More<Modifier, 26> },
                { "NiPSysColorModifier", More<Modifier, 4> },
                { "NiPSysGrowFadeModifier", More<Modifier, 12> },
                { "NiPSysGravityModifier", More<Modifier, 36> },
                { "NiPSysRotationModifier", [](Walk& w) {
                     Modifier(w);
                     w.Skip(w.version >= V(20, 0, 0, 2) ? 30 : 17);
                 } },
                { "NiPSysDragModifier", More<Modifier, 28> },
                { "NiPSysBombModifier", More<Modifier, 32> },
                { "NiPSysColliderManager", More<Modifier, 4> },
                { "NiPSysPlanarCollider", Fixed<54> },
                { "NiPSysSphericalCollider", Fixed<26> },
                { "NiPSysMeshUpdateModifier", [](Walk& w) {
                     Modifier(w);
                     w.References();
                 } },
                { "BSWindModifier", More<Modifier, 4> },
                { "BSParentVelocityModifier", More<Modifier, 4> },
                { "NiPSysBoxEmitter", More<Emitter, 16> },
                { "NiPSysCylinderEmitter", More<Emitter, 12> },
                { "NiPSysSphereEmitter", More<Emitter, 8> },
                { "BSPSysArrayEmitter", More<Emitter, 4> },
                { "NiPSysMeshEmitter", [](Walk& w) {
                     Emitter(w);
                     w.References();
                     w.Skip(20);
                 } },
            };
            return measures;
        }
    }

    NifBlockDirectoryResult DecodeOblivionNifBlockDirectory(std::span<const std::byte> bytes)
    {
        using Status = NifBlockDirectoryStatus;
        const auto failure = [](Status status, std::string error) {
            return NifBlockDirectoryResult{ status, {}, std::move(error) };
        };
        // Before 10.1 the line starts with "NetImmerse".
        constexpr std::string_view start = " File Format, Version ";
        const std::string_view head(reinterpret_cast<const char*>(bytes.data()),
            std::min<std::size_t>(bytes.size(), 64));
        std::size_t line = 0;
        while (line < bytes.size() && line < 64 && bytes[line] != std::byte{ '\n' }) ++line;
        if (line >= bytes.size() || head.substr(0, line).find(start) == head.npos) {
            return failure(Status::invalidHeader, "not a NIF");
        }
        Walk w(bytes, line + 1);
        w.version = w.Int();
        if (w.version != V(10, 0, 1, 0) && w.version != V(10, 0, 1, 2) &&
            w.version != V(10, 1, 0, 101) && w.version != V(10, 1, 0, 106) &&
            w.version != V(10, 2, 0, 0) && w.version != V(20, 0, 0, 4) &&
            w.version != V(20, 0, 0, 5)) {
            std::string text;
            for (const int shift : { 24, 16, 8, 0 }) {
                text += (text.empty() ? "" : ".") + std::to_string(w.version >> shift & 255u);
            }
            return failure(Status::unsupportedVersion, "NIF version " + text + " is not read");
        }
        if (w.version >= V(20, 0, 0, 4) && w.Byte() != 1) {
            return failure(Status::unsupportedEndian, "the NIF is not little-endian");
        }
        const auto user = w.Old() ? 0 : w.Int();
        const auto count = w.Int();
        if (user >= 10 || w.version == V(10, 0, 1, 2)) {
            w.stream = w.Int();
            for (int text = 0; text < 3; ++text) w.Skip(w.Byte());
        }
        if (!w.Good() || count > bytes.size() || w.stream > 11) {
            return failure(Status::invalidBlockCount, "the NIF header is damaged or not Oblivion's");
        }

        NifBlockDirectory directory;
        directory.source_ = bytes;
        directory.fileVersion_ = w.version;
        std::vector<Measure> measures;
        for (auto types = w.Short(); types > 0 && w.Good(); --types) {
            auto name = w.Text(w.Int());
            const auto known = Measures().find(name);
            measures.push_back(known == Measures().end() ? nullptr : known->second);
            directory.blockTypes_.push_back(std::move(name));
        }
        for (std::uint32_t i = 0; i < count && w.Good(); ++i) {
            const auto type = w.Short();
            if (type >= measures.size()) {
                return failure(Status::invalidBlockTypeIndex, "a block has no type");
            }
            directory.blocks_.push_back({ type, 0, 0 });
        }
        w.Array(4);  // groups
        for (auto& block : directory.blocks_) {
            const auto& type = directory.blockTypes_[block.typeIndex];
            // A zero stands before every block of the older files; before Havok's
            // own only from 10.1 on.
            const bool bare = w.Old() && type.starts_with("bhk");
            if (w.version <= V(10, 1, 0, 106) && !bare && w.Int() != 0) {
                return failure(Status::invalidBlockExtent, "no zero before a " + type);
            }
            if (!measures[block.typeIndex]) {
                return failure(Status::invalidBlockTypeTable, "unknown block type " + type);
            }
            block.dataOffset = w.At();
            measures[block.typeIndex](w);
            if (!w.Good()) {
                return failure(Status::invalidBlockExtent, "the NIF ends inside a " + type);
            }
            block.dataSize = std::uint32_t(w.At() - block.dataOffset);
        }
        for (auto roots = w.Int(); roots > 0 && w.Good(); --roots) {
            const auto root = w.Int();
            if (root == kNifNoReference) continue;
            if (root >= count) return failure(Status::invalidFooter, "a root is not a block");
            directory.rootIndices_.push_back(root);
        }
        if (!w.Good() || w.At() != bytes.size()) {
            return failure(Status::invalidFooter, "the blocks do not end where the NIF ends");
        }
        return { Status::ready, std::move(directory), {} };
    }
}
