#include "CollisionProbe.h"
#include "BSModelDBDemand.h"

#include "CollisionProbeContract.h"

#include <algorithm>
#include <limits>
#include <new>

namespace grass_oracle
{
    namespace
    {
        using collision_probe::ArraySummary;
        using collision_probe::CaptureRecord;
        using collision_probe::CaptureStatus;
        using collision_probe::ChunkSummary;
        using collision_probe::TransformSummary;

        constexpr std::size_t kMaximumDetailedElements = 8192u;

        std::atomic<bool> g_probeScheduled{ false };
        std::string g_modelPath;
        RE::NiPointer<RE::NiNode> g_retainedModel;

        bool IsReadableRange(std::uintptr_t address, std::size_t size)
        {
            if (address == 0u || size == 0u ||
                address > UINTPTR_MAX - size) {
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
                const auto regionBase = reinterpret_cast<std::uintptr_t>(
                    region.BaseAddress);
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

        template <class VariantArray>
        bool VtableMatchesAt(
            const void* object,
            const VariantArray& vtable)
        {
            if (!object || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(object),
                    sizeof(std::uintptr_t))) {
                return false;
            }
            const auto observed = *reinterpret_cast<const std::uintptr_t*>(
                object);
            if (observed == 0u) {
                return false;
            }
            return std::ranges::any_of(vtable, [&](const auto& variant) {
                return variant.address() == observed;
            });
        }

        std::string ObjectTypeName(const RE::NiObject* object)
        {
            if (!object || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(object),
                    sizeof(std::uintptr_t))) {
                return "<unreadable>";
            }
            const auto* rtti = object->GetRTTI();
            if (!rtti || !rtti->GetName()) {
                return "<unknown>";
            }
            const auto* name = rtti->GetName();
            constexpr std::size_t kMaximumTypeNameBytes = 128u;
            for (std::size_t length = 0u; length < kMaximumTypeNameBytes;
                 ++length) {
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(name + length),
                        sizeof(char))) {
                    return "<unreadable-type-name>";
                }
                if (name[length] == '\0') {
                    return std::string(name, length);
                }
            }
            return "<type-name-too-long>";
        }

        template <class T>
        bool CheckedArrayBytes(
            const RE::hkArray<T>& array,
            std::size_t& bytes,
            std::string& error)
        {
            const auto count = array.size();
            const auto capacity = array.capacity();
            if (count < 0 || capacity < 0 || count > capacity ||
                static_cast<std::size_t>(count) >
                    collision_probe::kMaximumArrayElements) {
                error = "native array count/capacity is invalid or exceeds limit";
                return false;
            }
            const auto elementCount = static_cast<std::size_t>(count);
            if (elementCount >
                std::numeric_limits<std::size_t>::max() / sizeof(T)) {
                error = "native array byte multiplication overflow";
                return false;
            }
            bytes = elementCount * sizeof(T);
            if (bytes > collision_probe::kMaximumArrayBytes) {
                error = "native array bytes exceed capture limit";
                return false;
            }
            if (bytes != 0u &&
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(array.data()), bytes)) {
                error = "native array storage is unreadable";
                return false;
            }
            return true;
        }

        template <class T>
        bool SummarizeArray(
            const RE::hkArray<T>& array,
            ArraySummary& output,
            std::size_t& aggregateBytes,
            std::string& error)
        {
            std::size_t bytes = 0u;
            if (!CheckedArrayBytes(array, bytes, error)) {
                return false;
            }
            if (aggregateBytes > collision_probe::kMaximumArrayBytes - bytes) {
                error = "aggregate native array bytes exceed capture limit";
                return false;
            }
            aggregateBytes += bytes;
            const auto count = array.size();
            const auto capacity = array.capacity();
            const auto* data = array.data();
            output.count = static_cast<std::uint32_t>(count);
            output.capacity = static_cast<std::uint32_t>(capacity);
            if (count == 0) {
                output.digest = collision_probe::Sha256Hex({});
            } else {
                output.digest = collision_probe::Sha256Hex(
                    std::as_bytes(std::span<const T>(
                        data, static_cast<std::size_t>(count))));
            }
            if (array.size() != count || array.capacity() != capacity ||
                array.data() != data) {
                error = "native array changed during capture";
                return false;
            }
            return true;
        }

        bool CaptureTransforms(
            const RE::hkpCompressedMeshShape& shape,
            CaptureRecord& capture,
            std::string& error)
        {
            const auto& array = shape.transforms;
            const auto count = array.size();
            std::size_t bytes = 0u;
            if (!CheckedArrayBytes(array, bytes, error)) {
                return false;
            }
            const auto* data = array.data();
            const auto capacity = array.capacity();
            if (bytes > collision_probe::kMaximumArrayBytes) {
                error = "native transform array bytes exceed capture limit";
                return false;
            }
            if (count < 0 || static_cast<std::size_t>(count) >
                    kMaximumDetailedElements) {
                error = "native transform array exceeds detailed capture limit";
                return false;
            }
            capture.transformValues.reserve(static_cast<std::size_t>(count));
            for (std::int32_t index = 0; index < count; ++index) {
                const auto& transform = data[index];
                TransformSummary value{};
                std::memcpy(
                    value.translation.data(),
                    std::addressof(transform.translation),
                    sizeof(value.translation));
                std::memcpy(
                    value.rotation.data(),
                    std::addressof(transform.rotation),
                    sizeof(value.rotation));
                std::memcpy(
                    value.scale.data(),
                    std::addressof(transform.scale),
                    sizeof(value.scale));
                capture.transformValues.push_back(value);
            }
            if (array.size() != count || array.capacity() != capacity ||
                array.data() != data) {
                error = "native transform array changed during capture";
                capture.status = CaptureStatus::mutation;
                return false;
            }
            return true;
        }

        bool CaptureChunks(
            const RE::hkpCompressedMeshShape& shape,
            CaptureRecord& capture,
            std::string& error)
        {
            const auto& array = shape.chunks;
            const auto count = array.size();
            std::size_t bytes = 0u;
            if (!CheckedArrayBytes(array, bytes, error)) {
                return false;
            }
            const auto* data = array.data();
            const auto capacity = array.capacity();
            if (bytes > collision_probe::kMaximumArrayBytes) {
                error = "native chunk array bytes exceed capture limit";
                return false;
            }
            if (count < 0 || static_cast<std::size_t>(count) >
                    kMaximumDetailedElements) {
                error = "native chunk array exceeds detailed capture limit";
                return false;
            }
            capture.chunkValues.reserve(static_cast<std::size_t>(count));
            for (std::int32_t index = 0; index < count; ++index) {
                const auto& chunk = data[index];
                capture.chunkValues.push_back(ChunkSummary{
                    chunk.transformIndex,
                    chunk.materialInfo,
                });
            }
            if (array.size() != count || array.capacity() != capacity ||
                array.data() != data) {
                error = "native chunk array changed during capture";
                capture.status = CaptureStatus::mutation;
                return false;
            }
            return true;
        }

        bool CaptureNativeShape(
            const RE::hkpCompressedMeshShape* shape,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!shape) {
                error = "native MOPP child is not an exact compressed mesh shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!VtableMatchesAt(shape, RE::VTABLE_hkpCompressedMeshShape)) {
                error = "native MOPP child has an unsupported shape type";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(shape), sizeof(*shape))) {
                error = "native compressed mesh shape object is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.compressedShapeType = "hkpCompressedMeshShape";
            std::size_t aggregateBytes = 0u;
            if (!SummarizeArray(
                    shape->materials,
                    capture.materials32,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->materials16,
                    capture.materials16,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->materials8,
                    capture.materials8,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->transforms,
                    capture.transforms,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->bigVertices,
                    capture.bigVertices,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->bigTriangles,
                    capture.bigTriangles,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->chunks,
                    capture.chunks,
                    aggregateBytes,
                    error) ||
                !SummarizeArray(
                    shape->convexPieces,
                    capture.convexPieces,
                    aggregateBytes,
                    error) ||
                !CaptureTransforms(*shape, capture, error) ||
                !CaptureChunks(*shape, capture, error)) {
                if (capture.status == CaptureStatus::ready) {
                    capture.status = CaptureStatus::truncated;
                }
                return false;
            }
            return true;
        }

        bool CaptureMoppBytes(
            const RE::hkMoppBvTreeShapeBase* mopp,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!mopp) {
                error = "native MOPP root is null";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(mopp), sizeof(*mopp))) {
                error = "native MOPP object is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            const auto* moppData = mopp->moppData;
            const auto moppSize = mopp->moppDataSize;
            if (moppSize == 0u ||
                moppSize > collision_probe::kMaximumMoppBytes ||
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(moppData), moppSize)) {
                error = "native MOPP data is unreadable or exceeds limit";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            std::vector<std::byte> copiedMopp(moppSize);
            std::memcpy(copiedMopp.data(), moppData, moppSize);
            if (mopp->moppData != moppData ||
                mopp->moppDataSize != moppSize) {
                error = "native MOPP data changed during capture";
                capture.status = CaptureStatus::mutation;
                return false;
            }
            capture.moppDataBytes = moppSize;
            capture.moppDigest = collision_probe::Sha256Hex(copiedMopp);
            std::memcpy(
                capture.moppCodeInfo.data(),
                std::addressof(mopp->codeInfoCopy),
                sizeof(capture.moppCodeInfo));
            return true;
        }

        bool CaptureCollisionChain(
            RE::NiAVObject* owner,
            RE::bhkCollisionObject* collision,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!collision || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(collision),
                    sizeof(*collision))) {
                error = "collision wrapper is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.collisionOwnerCount = 1u;
            capture.collisionObjectType = ObjectTypeName(collision);
            capture.collisionFlags = collision->flags.underlying();
            capture.collisionSceneObjectMatches =
                collision->sceneObject == owner;
            if (!capture.collisionSceneObjectMatches) {
                error = "collision wrapper scene owner disagrees with traversal owner";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }

            auto* body = collision->GetRigidBody();
            if (!body) {
                error = "collision wrapper has no rigid-body wrapper";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.bodyWorldNull = true;
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(body), sizeof(*body))) {
                error = "rigid-body wrapper is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.bodyType = ObjectTypeName(body);
            if (!body->referencedObject) {
                error = "rigid-body wrapper has no referenced native object";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            auto* referenced = body->referencedObject.get();
            if (!VtableMatchesAt(referenced, RE::VTABLE_hkpRigidBody) ||
                !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(referenced),
                    sizeof(RE::hkpRigidBody))) {
                error = "referenced native object is not exact hkpRigidBody";
                capture.status = VtableMatchesAt(
                                     referenced, RE::VTABLE_hkpRigidBody) ?
                                     CaptureStatus::unreadable :
                                     CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRigidVtableMatched = true;
            capture.nativeRigidType = "hkpRigidBody";
            const auto* nativeRigid = static_cast<const RE::hkpRigidBody*>(
                referenced);
            capture.bodyWorldNull = nativeRigid->world == nullptr;
            capture.bodyUserDataNull = nativeRigid->userData == 0u;
            if (!capture.bodyWorldNull) {
                error = "native rigid body is already world-attached";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            const auto* rootShape = nativeRigid->collidable.shape;
            capture.nativeRootShapePresent = rootShape != nullptr;
            if (!rootShape || !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(rootShape),
                    sizeof(RE::hkpShape))) {
                error = "native rigid body has no readable root shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeRuntimeType = static_cast<std::uint32_t>(
                rootShape->type);
            if (!VtableMatchesAt(
                    rootShape,
                    RE::VTABLE_hkpMoppBvTreeShape)) {
                if (VtableMatchesAt(
                        rootShape,
                        RE::VTABLE_hkMoppBvTreeShapeBase)) {
                    capture.nativeRootShapeType =
                        "hkMoppBvTreeShapeBase";
                    capture.moppType = "hkMoppBvTreeShapeBase";
                    if (!IsReadableRange(
                            reinterpret_cast<std::uintptr_t>(rootShape),
                            sizeof(RE::hkMoppBvTreeShapeBase))) {
                        error = "native MOPP base object is unreadable";
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    const auto* mopp = static_cast<
                        const RE::hkMoppBvTreeShapeBase*>(rootShape);
                    if (!CaptureMoppBytes(mopp, capture, error)) {
                        return false;
                    }
                    capture.status = CaptureStatus::unsupportedType;
                    error =
                        "native MOPP root exposes no concrete child-shape link";
                    return false;
                }
                if (VtableMatchesAt(
                        rootShape,
                        RE::VTABLE_hkpCompressedMeshShape)) {
                    capture.nativeRootShapeType =
                        "hkpCompressedMeshShape";
                    capture.compressedShapeType =
                        "hkpCompressedMeshShape";
                    if (!IsReadableRange(
                            reinterpret_cast<std::uintptr_t>(rootShape),
                            sizeof(RE::hkpCompressedMeshShape))) {
                        error = "native compressed shape object is unreadable";
                        capture.status = CaptureStatus::unreadable;
                        return false;
                    }
                    const auto* compressed = static_cast<
                        const RE::hkpCompressedMeshShape*>(rootShape);
                    if (!CaptureNativeShape(compressed, capture, error)) {
                        return false;
                    }
                    capture.status = CaptureStatus::unsupportedType;
                    error = "native root shape omits the serialized MOPP wrapper";
                    return false;
                }
                capture.nativeRootShapeType = "unsupported-native-shape";
                error = "native rigid body shape is not exact MOPP shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            capture.nativeRootShapeType = "hkpMoppBvTreeShape";
            capture.moppType = "hkpMoppBvTreeShape";
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(rootShape),
                    sizeof(RE::hkpMoppBvTreeShape))) {
                error = "native MOPP object is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            const auto* mopp = static_cast<const RE::hkpMoppBvTreeShape*>(
                rootShape);
            capture.moppChildPresent = mopp->child.childShape != nullptr;
            if (!capture.moppChildPresent) {
                error = "native MOPP shape has no child shape";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            if (!CaptureMoppBytes(mopp, capture, error)) {
                return false;
            }
            const auto* compressed = static_cast<
                const RE::hkpCompressedMeshShape*>(mopp->child.childShape);
            if (!VtableMatchesAt(
                    compressed,
                    RE::VTABLE_hkpCompressedMeshShape) ||
                !CaptureNativeShape(compressed, capture, error)) {
                return false;
            }
            auto* wrapperShape = netimmerse_cast<RE::bhkCompressedMeshShape*>(
                compressed->userData);
            if (wrapperShape && !IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(wrapperShape),
                    sizeof(*wrapperShape))) {
                error = "native compressed wrapper is unreadable";
                capture.status = CaptureStatus::unreadable;
                return false;
            }
            capture.compressedWrapperPresent = wrapperShape != nullptr;
            capture.compressedDataPresent =
                wrapperShape && static_cast<bool>(wrapperShape->data);
            if (!capture.compressedWrapperPresent ||
                !capture.compressedDataPresent) {
                error = "native compressed shape has no exact wrapper/data link";
                capture.status = CaptureStatus::unsupportedType;
                return false;
            }
            return true;
        }

        bool VisitChildren(
            RE::NiNode* node,
            std::uint32_t depth,
            std::array<std::pair<RE::NiAVObject*, std::uint32_t>,
                       collision_probe::kMaximumSceneObjects>& stack,
            std::size_t& stackSize,
            std::array<RE::NiAVObject*,
                       collision_probe::kMaximumSceneObjects>& seen,
            std::size_t& seenSize,
            CaptureRecord& capture,
            std::string& error)
        {
            if (!node || depth > collision_probe::kMaximumSceneDepth) {
                error = "scene traversal depth exceeds limit";
                capture.status = CaptureStatus::truncated;
                return false;
            }
            if (stackSize >= stack.size()) {
                error = "scene traversal stack exceeds limit";
                capture.status = CaptureStatus::truncated;
                return false;
            }
            stack[stackSize++] = { node, depth };
            while (stackSize != 0u) {
                const auto [object, objectDepth] = stack[--stackSize];
                if (!object || seenSize >= seen.size()) {
                    error = "scene traversal encountered null or too many objects";
                    capture.status = CaptureStatus::truncated;
                    return false;
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(object),
                        sizeof(RE::NiAVObject))) {
                    error = "scene object is unreadable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                if (std::ranges::find(seen.begin(), seen.begin() + seenSize, object) !=
                    seen.begin() + seenSize) {
                    error = "scene traversal encountered a cycle or duplicate object";
                    capture.status = CaptureStatus::mutation;
                    return false;
                }
                seen[seenSize++] = object;
                ++capture.sceneObjectCount;
                capture.maximumDepth =
                    (std::max)(capture.maximumDepth, objectDepth);
                if (capture.sceneObjectCount > collision_probe::kMaximumSceneObjects) {
                    error = "scene object count exceeds limit";
                    capture.status = CaptureStatus::truncated;
                    return false;
                }

                auto* collision = netimmerse_cast<RE::bhkCollisionObject*>(
                    object->collisionObject.get());
                if (collision) {
                    if (capture.collisionOwnerCount != 0u) {
                        error = "multiple collision owners are not a bounded single-owner capture";
                        capture.status = CaptureStatus::unsupportedType;
                        return false;
                    }
                    if (!CaptureCollisionChain(object, collision, capture, error)) {
                        return false;
                    }
                }

                auto* childNode = object->AsNode();
                if (!childNode) {
                    continue;
                }
                if (!IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(childNode),
                        sizeof(RE::NiNode))) {
                    error = "scene node is unreadable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                const auto& children = childNode->GetChildren();
                const auto count = children.size();
                const auto capacity = children.capacity();
                const auto* childData = children.begin();
                if (count > capacity || count >
                        collision_probe::kMaximumSceneObjects ||
                    static_cast<std::size_t>(count) >
                        std::numeric_limits<std::size_t>::max() /
                            sizeof(RE::NiPointer<RE::NiAVObject>) ||
                    (count != 0u && !IsReadableRange(
                        reinterpret_cast<std::uintptr_t>(childData),
                        static_cast<std::size_t>(count) * sizeof(RE::NiPointer<RE::NiAVObject>)))) {
                    error = "scene child array is invalid or unreadable";
                    capture.status = CaptureStatus::unreadable;
                    return false;
                }
                for (std::size_t index = count; index != 0u; --index) {
                    auto* child = children[index - 1u].get();
                    if (stackSize >= stack.size()) {
                        error = "scene traversal stack exceeds limit";
                        capture.status = CaptureStatus::truncated;
                        return false;
                    }
                    stack[stackSize++] = { child, objectDepth + 1u };
                }
                if (children.size() != count ||
                    children.capacity() != capacity ||
                    children.begin() != childData) {
                    error = "scene child array changed during capture";
                    capture.status = CaptureStatus::mutation;
                    return false;
                }
            }
            return true;
        }

        CaptureRecord CaptureModel(
            const std::string& modelPath,
            RE::NiPointer<RE::NiNode>& model)
        {
            CaptureRecord capture{};
            capture.modelPath = modelPath;
            capture.status = CaptureStatus::ready;
            capture.rootPresent = static_cast<bool>(model);
            if (!model) {
                capture.status = CaptureStatus::unsupportedType;
                capture.error = "Demand returned no model root";
                return capture;
            }
            if (!IsReadableRange(
                    reinterpret_cast<std::uintptr_t>(model.get()),
                    sizeof(RE::NiNode))) {
                capture.status = CaptureStatus::unreadable;
                capture.error = "Demand returned an unreadable model root";
                return capture;
            }
            capture.rootParentNull = model->parent == nullptr;
            capture.rootUserDataNull = model->GetUserData() == nullptr;
            if (!capture.rootParentNull || !capture.rootUserDataNull) {
                capture.status = CaptureStatus::unsupportedType;
                capture.error = "Demand returned an attached model root";
                return capture;
            }
            std::array<std::pair<RE::NiAVObject*, std::uint32_t>,
                       collision_probe::kMaximumSceneObjects> stack{};
            std::array<RE::NiAVObject*,
                       collision_probe::kMaximumSceneObjects> seen{};
            std::size_t stackSize = 0u;
            std::size_t seenSize = 0u;
            std::string error;
            if (!VisitChildren(
                    model.get(),
                    0u,
                    stack,
                    stackSize,
                    seen,
                    seenSize,
                    capture,
                    error)) {
                capture.error = std::move(error);
                return capture;
            }
            if (capture.collisionOwnerCount == 0u) {
                capture.status = CaptureStatus::unsupportedType;
                capture.error = "Demand graph contains no collision owner";
            }
            return capture;
        }

        void EmitCapture(const CaptureRecord& capture)
        {
            SKSE::log::info("{}", collision_probe::ToJson(capture));
            SKSE::log::info(
                "Collision loader capture complete: status={} digest={}",
                collision_probe::CaptureStatusName(capture.status),
                collision_probe::DiagnosticDigest(capture));
        }

        void RunCapture()
        {
            try {
                const auto capture = CaptureModel(g_modelPath, g_retainedModel);
                EmitCapture(capture);
            } catch (const std::bad_alloc&) {
                SKSE::log::critical(
                    "Collision loader capture aborted: allocation failure");
            } catch (...) {
                SKSE::log::critical(
                    "Collision loader capture aborted: unknown exception");
            }
        }

        void RunDemand()
        {
            try {
                RE::BSModelDB::DBTraits::ArgsType args{};
                RE::NiPointer<RE::NiNode> model;
                auto demandPath = g_modelPath;
                std::ranges::replace(demandPath, '/', '\\');
                const auto error = RE::BSModelDB::Demand(
                    demandPath.c_str(),
                    model,
                    args);
                g_retainedModel = std::move(model);
                auto capture = CaptureRecord{};
                capture.modelPath = g_modelPath;
                if (error != RE::BSResource::ErrorCode::kNone) {
                    capture.status = CaptureStatus::demandError;
                    capture.demandError = static_cast<std::uint32_t>(error);
                    capture.error = "BSModelDB::Demand returned an error";
                    EmitCapture(capture);
                } else {
                    auto* tasks = SKSE::GetTaskInterface();
                    if (!tasks) {
                        capture.status = CaptureStatus::unsupportedType;
                        capture.error =
                            "task interface unavailable for post-Demand capture";
                        EmitCapture(capture);
                        return;
                    }
                    SKSE::log::info(
                        "Collision loader Demand returned a model; deferring "
                        "link capture by one game task");
                    tasks->AddTask(RunCapture);
                }
            } catch (const std::bad_alloc&) {
                SKSE::log::critical(
                    "Collision loader Demand aborted: allocation failure");
            } catch (...) {
                SKSE::log::critical(
                    "Collision loader Demand aborted: unknown exception");
            }
        }

        void CollisionMessageHandler(SKSE::MessagingInterface::Message* message)
        {
            if (!message || message->type != SKSE::MessagingInterface::kDataLoaded ||
                g_probeScheduled.exchange(true, std::memory_order_acq_rel)) {
                return;
            }
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                SKSE::log::critical(
                    "Collision loader probe: task interface unavailable");
                return;
            }
            SKSE::log::info(
                "Collision loader probe scheduling direct BSModelDB::Demand "
                "after kDataLoaded: model={}",
                g_modelPath);
            tasks->AddTask(RunDemand);
        }
    }

    bool InstallCollisionProbe(std::string modelPath)
    {
        const auto normalized = collision_probe::NormalizeModelPath(modelPath);
        if (!normalized.valid) {
            SKSE::log::critical(
                "Collision loader probe rejected model path: {}",
                normalized.error);
            return false;
        }
        g_modelPath = normalized.normalized;
        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging || !messaging->RegisterListener(CollisionMessageHandler)) {
            SKSE::log::critical(
                "Collision loader probe could not register messaging listener");
            return false;
        }
        SKSE::log::info(
            "Collision loader probe active: direct RE::BSModelDB::Demand "
            "relocation=RELOCATION_ID(74040,75782), model={}",
            g_modelPath);
        return true;
    }
}
