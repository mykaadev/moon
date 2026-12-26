#pragma once

#include "Core/CoreMinimal.h"

// How far a structure may grow
struct FAssemblyLimits final
{
    /** How many joins from the first piece the pools reach; past it, the fallback pools close what is left open */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(64))
    int32 MaxDepth = 5;

    /** The most pieces it has */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(4096))
    int32 MaxPieces = 64;

    /** How far from the start any part of a piece may reach, seen from above; 0 for any distance */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float MaxDistance = 0.0f;
};

// One piece of an assembled structure, placed
struct FAssemblyPlacement final
{
    /** The piece's pool, an index into the set's pools */
    int32 Pool = 0;

    /** The piece, an index into its pool's pieces */
    int32 Piece = 0;

    /** Where its origin stands */
    FVector Location;

    /** How far it is turned about up, in degrees */
    float Yaw = 0.0f;

    /** How many joins lie between it and the first piece, which is 0 */
    int32 Depth = 0;

    /** The placement it joins, an index into the placements; IndexNone for the first */
    int32 Parent = IndexNone;

    /** Its socket that joins the parent, an index into its sockets; IndexNone for the first */
    int32 ParentSocket = IndexNone;

    /** Its place in the world, turned about up and not scaled */
    [[nodiscard]] FTransform GetTransform() const;
};

// A socket of a placed piece that nothing joined, for the game to close, such as with a wall over a door
struct FAssemblyOpenSocket final
{
    /** The placed piece, an index into the placements */
    int32 Placement = 0;

    /** The socket, an index into the piece's sockets */
    int32 Socket = 0;

    /** Where it is in the world */
    FVector Location;

    /** The way it faces in the world, in degrees about up */
    float Yaw = 0.0f;
};

// An item of a placed piece, in the world
struct FAssemblyPlacedItem final
{
    /** What it is, in the game's own words */
    FString Kind;

    /** Where it stands */
    FVector Location;

    /** How far it is turned about up, in degrees */
    float Yaw = 0.0f;

    /** How much larger than usual it is */
    float Scale = 1.0f;

    /** The placed piece it belongs to, an index into the placements */
    int32 Placement = 0;
};

// A structure that the pieces of a set made
struct FAssemblyResult final
{
    /** The placed pieces, the first piece first */
    TArray<FAssemblyPlacement> Pieces;

    /** The sockets that nothing joined */
    TArray<FAssemblyOpenSocket> OpenSockets;
};

// Says whether a piece may stand where the assembly would put it, such as only on dry land
using FAssemblyAccept = TFunction<bool(const FAssemblyPlacement& Placement, const struct FAssemblyPiece& Piece)>;
