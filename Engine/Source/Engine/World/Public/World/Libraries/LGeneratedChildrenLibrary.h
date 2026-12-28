#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// The generated children a subsystem keeps under an entity, such as terrain chunks
class LGeneratedChildrenLibrary final
{
public: // Functions
    LGeneratedChildrenLibrary() = delete;

    /** Every generated child of Maker, in the order of its children */
    [[nodiscard]] static TArray<FEntity> Gather(FEntity Maker);

    /** The generated child of Maker whose Key is Key, made with Name when there is none */
    [[nodiscard]] static FEntity FindOrMake(FEntity Maker, uint64 Key, FStringView Name);

    /** A new generated child of Maker with Key and Name, at Maker's place */
    static FEntity Make(FEntity Maker, uint64 Key, FStringView Name);

    /** Destroys every generated child of Maker */
    static void DestroyAll(FEntity Maker);

    /** Destroys the generated children of Maker whose key is Num or more, except the one with the key Kept */
    static void DestroyFrom(FEntity Maker, int32 Num, uint64 Kept = UINT64_MAX);

    /** Moves Child to Location below its maker, without telling of a change when it is there already */
    static void SetLocation(FEntity Child, const FVector& Location);

    /** Shows Mesh on Child, without telling of a change when it shows it already */
    static void SetMesh(FEntity Child, FAssetId Mesh);
};
