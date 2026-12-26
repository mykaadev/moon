#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FWorldAssetTypes.h"

// A place on a piece where another piece joins, facing out of the piece. A placed piece's socket takes a new piece
// from its Pool, joined at one of the new piece's sockets whose Name is the placed socket's Target
struct FAssemblySocket final
{
    /** What the socket is, for others to name as their target, such as "street" or "door" */
    MPROPERTY(EditAnywhere)
    FString Name;

    /** The name of the sockets that may join this one */
    MPROPERTY(EditAnywhere)
    FString Target;

    /** The pool that the joining piece comes from; empty for a socket that only receives */
    MPROPERTY(EditAnywhere)
    FString Pool;

    /** Where it is on the piece, from the piece's origin */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector Location;

    /** The way it faces, out of the piece, turned about up from the piece's forward */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"))
    float Yaw = 0.0f;
};

// Something on a piece that the game places itself, by a name it knows: a prop, a chest, a light or an enemy
struct FAssemblyItem final
{
    /** What it is, in the game's own words */
    MPROPERTY(EditAnywhere)
    FString Kind;

    /** Where it stands, from the piece's origin */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector Location;

    /** How far it is turned about up */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"))
    float Yaw = 0.0f;

    /** How much larger than usual it is */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float Scale = 1.0f;
};

// One piece of a structure: the room it takes, where others join it, and what it is made of, a prefab or items
struct FAssemblyPiece final
{
    /** Its name, for the log and for the game */
    MPROPERTY(EditAnywhere)
    FString Name;

    /** The prefab it places, when it is made of one. With no sockets below, the prefab's Assembly Socket entities give them */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Prefab;

    /** The corner of the room it takes with the lowest X, Y and Z, from its origin. No two pieces' rooms overlap */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector BoundsMin = FVector(-100.0f, -100.0f, 0.0f);

    /** The corner of the room it takes with the highest X, Y and Z */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector BoundsMax = FVector(100.0f, 100.0f, 300.0f);

    /** Where others join it */
    MPROPERTY(EditAnywhere)
    TArray<FAssemblySocket> Sockets;

    /** What it holds that the game places itself */
    MPROPERTY(EditAnywhere)
    TArray<FAssemblyItem> Items;

    /** How often it is picked against the other pieces of its pool */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Weight = 1.0f;

    /** The most of it that one structure has; 0 for any number */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 MaxCount = 0;
};

// Pieces that may fill one kind of socket, such as streets, houses or dead ends
struct FPiecePool final
{
    /** Its name, which sockets give as their pool */
    MPROPERTY(EditAnywhere)
    FString Name;

    /** The pool that closes the sockets of this one where the structure is as deep as it may grow, or where none of
     * these pieces fits, such as dead ends for streets; empty to leave them open */
    MPROPERTY(EditAnywhere)
    FString Fallback;

    /** Its pieces */
    MPROPERTY(EditAnywhere)
    TArray<FAssemblyPiece> Pieces;
};

// The pools of pieces that structures are assembled from, such as the streets, houses and wells of a village
struct MSTRUCT(DisplayName("Piece Set")) FPieceSet final
{
public: // Functions
    /** The index of the pool named Name, or IndexNone */
    [[nodiscard]] int32 FindPool(FStringView Name) const;

public: // Variables
    /** Its pools */
    MPROPERTY(EditAnywhere)
    TArray<FPiecePool> Pools;
};
