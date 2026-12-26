#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Assembly/Types/AssemblyTypes.h"
#include "ProceduralContent/Assembly/Types/FPieceSet.h"

// Assembles a structure from the pools of a piece set: it places a piece of the start pool, then fills each open
// socket with a piece of the socket's pool, turned to face it, as long as the piece takes no room that another took.
// The same set, start and seed give the same structure. It only computes the places: LAssemblyPrefabsLibrary makes the
// prefabs, and the game places the items
class LAssemblyLibrary final
{
public: // Functions
    LAssemblyLibrary() = delete;

    /** The structure that grows from a piece of StartPool with its origin at Location, turned Yaw degrees about up,
     * within Limits. Accept may refuse a piece where it would stand. Empty when no piece of the pool can start */
    [[nodiscard]] static FAssemblyResult Build(const FPieceSet& Set, FStringView StartPool, const FVector& Location, float Yaw,
        const FAssemblyLimits& Limits, uint64 Seed, const FAssemblyAccept& Accept = {});

    /** The items of every placed piece of Result, in the world */
    [[nodiscard]] static TArray<FAssemblyPlacedItem> GetItems(const FPieceSet& Set, const FAssemblyResult& Result);

    /** The piece of Set that Placement placed */
    [[nodiscard]] static const FAssemblyPiece& GetPiece(const FPieceSet& Set, const FAssemblyPlacement& Placement);

    /** Where the socket Socket of the piece that Placement placed is in the world, and the way it faces */
    static void GetSocketPlace(const FPieceSet& Set, const FAssemblyPlacement& Placement, int32 Socket, FVector& OutLocation, float& OutYaw);

    /** Location turned Yaw degrees about up, around the origin */
    [[nodiscard]] static FVector TurnAboutUp(const FVector& Location, float Yaw);
};
