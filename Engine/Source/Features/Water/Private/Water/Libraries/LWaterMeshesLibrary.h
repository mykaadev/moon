#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// Makes the meshes of water surfaces
class LWaterMeshesLibrary final
{
public: // Functions
    LWaterMeshesLibrary() = delete;

    /** The triangles of a sheet of Rows by Columns corners, a row after the other, which faces the way its corners do */
    [[nodiscard]] static FMeshData MakeSheet(TArray<FMeshVertex> Corners, int32 Columns);

    /** Vertices and Indices as a mesh with one material */
    [[nodiscard]] static FMeshData Finish(TArray<FMeshVertex> Vertices, TArray<uint32> Indices);
};
