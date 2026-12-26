#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// The clip of a sequence, ready for the nodes of one mesh
struct FSequenceClip final
{
    /** The mesh that the clip moves */
    TSharedPtr<const FMeshData> Mesh;

    /** The clip, whose tracks name nodes of Mesh: one of Model, or Made */
    const FMeshClip* Clip = nullptr;

    /** The model that has the clip; null for one that was made */
    TSharedPtr<const FMeshData> Model;

    /** The clip of a model with other nodes, changed for those of Mesh */
    FMeshClip Made;
};
