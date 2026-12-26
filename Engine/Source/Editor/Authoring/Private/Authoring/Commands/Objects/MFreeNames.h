#pragma once

#include "Authoring/Commands/Types/FTakenNumbers.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Gives many entities of a world names that no other has, for one walk over its names. No name may get free meanwhile
class MFreeNames final
{
public:
    explicit MFreeNames(class MWorld& World);

public: // Functions
    /** Base if it is free, else Base with the first free number; it counts as taken from then on */
    [[nodiscard]] FString Take(FStringView Base);

    /** Gives Entity a free name close to its own, which it keeps when it is the only one that has it */
    void Rename(FEntity Entity);

private:
    /** How many entities have each name */
    TMap<FString, int32> Uses;

    /** The taken numbers of each stem */
    TMap<FString, FTakenNumbers> TakenNumbers;
};
