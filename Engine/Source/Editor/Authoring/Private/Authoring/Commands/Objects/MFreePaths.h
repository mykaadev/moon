#pragma once

#include "Authoring/Commands/Types/FTakenNumbers.h"
#include "Core/CoreMinimal.h"

// Gives the files and folders that one command makes paths that nothing uses, asking the disk little more than once for each.
// What it gave, or found on the disk, may not get free meanwhile
class MFreePaths final
{
public: // Functions
    /** The path in Directory of Base with Extension if it is free, else with the first free one of _2, _3 and so on. It counts as
        taken from then on */
    [[nodiscard]] FString Take(FStringView Directory, FStringView Base, FStringView Extension);

private: // Variables
    /** The paths given so far, in lowercase, as most disks ignore capitals */
    TSet<FString> Given;

    /** The taken numbers of each directory, stem and extension */
    TMap<FString, FTakenNumbers> TakenNumbers;
};
