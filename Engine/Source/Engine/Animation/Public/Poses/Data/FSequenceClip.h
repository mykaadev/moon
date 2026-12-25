#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"

// The clip of a sequence, ready for the nodes of one mesh
struct FSequenceClip final
{
    /** The mesh that the clip moves */
    TSharedPtr<const FMeshData> Mesh;

    /** The clip, whose tracks name nodes of Mesh */
    FMeshClip Clip;
};
