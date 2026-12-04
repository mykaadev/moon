#pragma once

#include "CoreMinimal.h"
#include "Math/FVector.h"

// The triangles of one mesh asset, kept on the CPU so the viewport can test a line of sight
// against them and draw their edges
struct FPickMesh final
{
    /** The corners, in the mesh's own space, in centimeters */
    TArray<FVector> Positions;

    /** Three per triangle, each naming a corner */
    TArray<uint32> Indices;

    /** The loaded mesh the triangles were read for; a reloaded mesh is another, so they are read again */
    TWeakPtr<class MStaticMesh> Source;
};
