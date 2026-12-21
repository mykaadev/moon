#pragma once

#include "Assembly/AssemblyTypes.h"
#include "Assembly/Data/FPieceSet.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// Pieces made of prefabs: reads their sockets from the prefabs' Assembly Socket entities, and makes the prefabs of an
// assembled structure in a world
class FAssemblyPrefabs final
{
public: // Functions
    FAssemblyPrefabs() = delete;

    /** The sockets that the Assembly Socket entities of Prefab mark, from its root, in the order of their paths */
    [[nodiscard]] static TArray<FAssemblySocket> ReadSockets(class MPrefabLibrary& Prefabs, FAssetId Prefab);

    /** A copy of Set in which each piece with a prefab and no sockets has the sockets of its prefab */
    [[nodiscard]] static FPieceSet Resolve(const FPieceSet& Set, class MPrefabLibrary& Prefabs);

    /** Makes the prefab of each placed piece of Result in World at its place, under Parent when it is given. Returns
     * the root of each, in the order of the placements; an invalid entity for a piece without a prefab */
    static TArray<MEntity> Spawn(class MWorld& World, class MPrefabLibrary& Prefabs, const FPieceSet& Set,
        const FAssemblyResult& Result, MEntity Parent = {});
};
