#include "ogc/NifPrimitiveChainOwnerIdentity.h"
#include "ogc/NifCollisionAssetCatalog.h"

namespace ogc
{
    NifPrimitiveChainOwnerTargetRelation
        ClassifyNifPrimitiveChainOwnerTarget(
            const NifCollisionOwnerResult& owner,
            const NifSerializedPrimitiveCollisionChain& chain) noexcept
    {
        const auto target = chain.collisionObject.targetPointerReference;
        if (target == kNifNoReference)
            return NifPrimitiveChainOwnerTargetRelation::null;
        if (target == owner.ownerBlockIndex)
            return NifPrimitiveChainOwnerTargetRelation::exactOwner;
        return chain.collisionObject.targetPointerReachableAvObject ?
            NifPrimitiveChainOwnerTargetRelation::otherReachableAvObject :
            NifPrimitiveChainOwnerTargetRelation::otherAvObject;
    }

    NifPrimitiveChainOwnerIdentityStatus
        ValidateNifPrimitiveChainOwnerIdentity(
            const NifCollisionOwnerResult& owner,
            const NifSerializedPrimitiveCollisionChain& chain,
            std::uint32_t shapeBlock) noexcept
    {
        const auto ownerBlock = owner.ownerBlockIndex;
        const auto collisionBlock = chain.collisionObject.blockIndex;
        const auto rigidBlock = chain.rigidBody.blockIndex;
        if (ownerBlock == collisionBlock || ownerBlock == rigidBlock ||
            ownerBlock == shapeBlock || collisionBlock == rigidBlock ||
            collisionBlock == shapeBlock || rigidBlock == shapeBlock ||
            chain.ownerBlockIndex != ownerBlock ||
            chain.collisionObject.bodyChildReference != rigidBlock ||
            chain.rigidBody.shapeChildReference != shapeBlock) {
            return NifPrimitiveChainOwnerIdentityStatus::invalidBlockIdentity;
        }
        const auto target = chain.collisionObject.targetPointerReference;
        if (target != kNifNoReference && target != ownerBlock) {
            return NifPrimitiveChainOwnerIdentityStatus::targetOwnerMismatch;
        }
        return NifPrimitiveChainOwnerIdentityStatus::valid;
    }
}
