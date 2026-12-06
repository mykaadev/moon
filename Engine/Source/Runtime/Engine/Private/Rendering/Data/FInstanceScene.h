#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// The meshes one scene draws, kept by the renderer from frame to frame by slot: its own copy,
// changed at once by each call, which everything the GPU keeps of them is made from
struct FInstanceScene final
{
    /** By slot: the mesh, or null where the slot is free */
    TArray<TSharedPtr<const class MStaticMesh>> Meshes;

    /** By slot: where its mesh is and how it looks */
    TArray<FRenderMesh> Instances;
};
