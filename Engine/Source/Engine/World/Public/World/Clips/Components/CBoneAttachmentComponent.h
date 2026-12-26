#pragma once

#include "Core/CoreMinimal.h"

// Holds the entity to a bone or a socket of its parent's mesh, such as a sword in a hand. Its transform is then relative to that
struct MSTRUCT(DisplayName("Attach to Bone")) CBoneAttachmentComponent final
{
    /** The bone or socket, by its name in the mesh */
    MPROPERTY(EditAnywhere, Options("ParentBones"), Tooltip("The bone or the socket of the parent's mesh that it moves with. Its own transform is then relative to that"))
    FString Bone;
};
