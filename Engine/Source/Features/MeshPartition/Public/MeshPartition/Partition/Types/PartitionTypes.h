#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// Makes the mesh of piece Piece on a worker, at full detail; it reads only what it holds
using FPieceBuild = TFunction<FMeshData(int32 Piece)>;

// What the pieces of a partition are for
enum class EPieceUse : uint8
{
    Draw,    // Cut into clusters, so that each view draws only what it can show
    Collide, // Left as they are, for physics
};
