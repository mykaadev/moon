#pragma once

#include "CoreMinimal.h"

// The log category of Moon Miner
inline constexpr FLogCategory LogMoonMiner{"MoonMiner"};

// The screens of game UI, from the .widget files that the startup data names
struct FMoonMinerScreens final
{
    /** The HUD while a run is on */
    TUniquePtr<class MWidgetScreen> Hud;

    /** The title screen, with its menu */
    TUniquePtr<class MWidgetScreen> Title;

    /** The end of a run, with its menu */
    TUniquePtr<class MWidgetScreen> GameOver;
};

// Which screen the game shows
enum class EMoonMinerState : uint8
{
    Title,    // The name and the controls, over a field that plays itself
    Playing,  // A run
    GameOver, // The result of the run
};
