#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Where the bones and sockets of an entity's mesh are, and what is attached to them
class LBoneAttachmentsLibrary final
{
public: // Functions
    LBoneAttachmentsLibrary() = delete;

    /** True when a child of Entity is attached to a bone */
    [[nodiscard]] static bool HasAny(FEntity Entity);

    /** Where the bone or socket Bone of Entity's mesh is in the space of Entity, after the last step. Not set without such a bone, or while the mesh is read */
    [[nodiscard]] static TOptional<FTransform> FindPlace(FEntity Entity, FStringView Bone, class MAssetLoader& Loader);

    /** Attaches Child to the bone or socket Bone of its parent's mesh, at once and without an offset. False without a parent */
    static bool Attach(FEntity Child, FStringView Bone);
};
