#pragma once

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
};
