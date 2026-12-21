#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"

// Makes the mesh of piece Piece on a worker, without its FirstLevel finest levels; it reads only what it holds
using FPieceBuild = TFunction<FMeshData(int32 Piece, int32 FirstLevel)>;
