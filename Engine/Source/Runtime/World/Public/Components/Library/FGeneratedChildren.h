#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// The generated children a subsystem keeps under an entity, such as a terrain's chunks or a
// scatter's rocks: each marked by its Key, never saved, and replaced whenever its maker likes
//
//     const MEntity Chunk = FGeneratedChildren::FindOrMake(Terrain, 7, "Ground Chunk 7");
//     FGeneratedChildren::DestroyAll(Terrain);
class FGeneratedChildren final
{
public: // Functions
    FGeneratedChildren() = delete;

    /** Every generated child of Maker, in the order of its children */
    [[nodiscard]] static TArray<MEntity> Gather(MEntity Maker);

    /** The generated child of Maker whose Key is Key, made with Name when there is none */
    [[nodiscard]] static MEntity FindOrMake(MEntity Maker, uint64 Key, FStringView Name);

    /** A new generated child of Maker with Key and Name, at Maker's place */
    static MEntity Make(MEntity Maker, uint64 Key, FStringView Name);

    /** Destroys every generated child of Maker */
    static void DestroyAll(MEntity Maker);
};
