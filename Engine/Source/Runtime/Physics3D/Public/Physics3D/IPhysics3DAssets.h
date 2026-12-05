#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Physics3D/Physics3DTypes.h"

// Where the 3D physics reads the shapes that come from assets: the points of a mesh for a
// convex hull, and the image of a height field. The application gives the physics one that
// reads the project's content; a test gives one that makes shapes in memory
//
//     World.AddSubsystem<MPhysics3D>(ETickGroup::Physics, &Jobs, &PhysicsAssets); // a world without registered types
class IPhysics3DAssets
{
public: // Functions
    /** Virtual, so the owner can destroy any kind */
    virtual ~IPhysics3DAssets() = default;

    /** The corners of the mesh Id, in centimeters, in the mesh's own space */
    [[nodiscard]] virtual TResult<TArray<FVector>> LoadMeshPoints(FAssetId Id) = 0;

    /** The heights of the 16-bit grayscale image Id */
    [[nodiscard]] virtual TResult<FHeightMap3D> LoadHeightMap(FAssetId Id) = 0;
};
