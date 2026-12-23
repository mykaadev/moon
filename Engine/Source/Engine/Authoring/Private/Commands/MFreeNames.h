#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// Gives many entities of a world names that no other has, for one walk over its names. No name may get free meanwhile
class MFreeNames final
{
public:
    explicit MFreeNames(class MWorld& World);

public: // Functions
    /** Base if it is free, else Base with the first free number; it counts as taken from then on */
    [[nodiscard]] FString Take(FStringView Base);

    /** Gives Entity a free name close to its own, which it keeps when it is the only one that has it */
    void Rename(MEntity Entity);

private:
    // Numbers of one stem that are all taken, so that a search goes past them in one step
    struct FTakenNumbers final
    {
        int32 First = 0;
        int32 Last = 0;
    };

    /** How many entities have each name */
    TMap<FString, int32> Uses;

    TMap<FString, FTakenNumbers> TakenNumbers;
};
