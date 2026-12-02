#pragma once

#include "CoreMinimal.h"

// The log category of Moon Miner
inline constexpr FLogCategory LogMoonMiner{"MoonMiner"};

// One line of the controls list on the title screen
struct FControlHint final
{
    /** The keys */
    FStringView Keys;

    /** What the keys do */
    FStringView Action;
};

// Which screen the game shows
enum class EMoonMinerState : uint8
{
    Title,    // The name and the controls, over a field that plays itself
    Playing,  // A run
    GameOver, // The result of the run
};
