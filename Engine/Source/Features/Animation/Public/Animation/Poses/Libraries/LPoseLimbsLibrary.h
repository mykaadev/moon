#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"

// Bends the arms and legs of a pose
class LPoseLimbsLibrary final
{
public: // Functions
    LPoseLimbsLibrary() = delete;

    /** Turns the two nodes of Mesh above End, such as an arm and a forearm, so that End gets to Target, or as near as they reach. End keeps the way that it faces.
        Target is in the space of the mesh. Bend is the way that the joint between goes in that space; without a length it bends as it does in Pose */
    static void Reach(const struct FMeshData& Mesh, TArray<FTransform>& Pose, int32 End, const FVector& Target, const FVector& Bend);
};
