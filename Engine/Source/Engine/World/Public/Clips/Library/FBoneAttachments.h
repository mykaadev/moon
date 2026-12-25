#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// Where the bones and sockets of an entity's mesh are, and what is attached to them
class FBoneAttachments final
{
public: // Functions
    FBoneAttachments() = delete;

    /** True when a child of Entity is attached to a bone */
    [[nodiscard]] static bool HasAny(MEntity Entity);

    /** Where the bone or socket Bone of Entity's mesh is in the space of Entity, after the last step. Not set without such a bone, or while the mesh is read */
    [[nodiscard]] static TOptional<FTransform> FindPlace(MEntity Entity, FStringView Bone, class MAssetLoader& Loader);

    /** Attaches Child to the bone or socket Bone of its parent's mesh, at once and without an offset. False without a parent */
    static bool Attach(MEntity Child, FStringView Bone);
};
