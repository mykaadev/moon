#pragma once

#include "CoreMinimal.h"

// What Moon Miner keeps between runs of the game
struct MSTRUCT() FMoonMinerSave final
{
    /** The best score ever banked */
    MPROPERTY()
    int32 BestScore = 0;
};
