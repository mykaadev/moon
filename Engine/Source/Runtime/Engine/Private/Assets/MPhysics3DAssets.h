#pragma once

#include "CoreMinimal.h"
#include "Physics3D/IPhysics3DAssets.h"

// Reads the shapes of 3D colliders from the project's content: the corners of a glTF mesh, and
// the gray of a PNG height map. It reads the files at once, on the calling thread
class MPhysics3DAssets final : public IPhysics3DAssets
{
public: // Functions
    /** Constructor */
    explicit MPhysics3DAssets(const class MAssetManager& InAssets);

    MPhysics3DAssets(const MPhysics3DAssets&) = delete;
    MPhysics3DAssets& operator=(const MPhysics3DAssets&) = delete;

    //~ Begin IPhysics3DAssets
    [[nodiscard]] TResult<TArray<FVector>> LoadMeshPoints(FAssetId Id) override;
    [[nodiscard]] TResult<FHeightMap3D> LoadHeightMap(FAssetId Id) override;
    //~ End IPhysics3DAssets

private: // Variables
    /** Finds the source files of assets; the application owns it */
    const class MAssetManager& Assets;
};
