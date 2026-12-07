#pragma once

#include "CoreMinimal.h"
#include "Game/GameTypes.h"
#include "Run/RunTypes.h"

// What Moon Miner's screens show in one frame
struct FMoonMinerHudState final
{
    /** The screen to draw */
    EMoonMinerState Screen = EMoonMinerState::Title;

    /** Oxygen left, from 0 to 1 */
    float OxygenFraction = 1.0f;

    /** Seconds left in the run */
    float TimeLeft = 0.0f;

    /** How much of the hit flash is left, from 0 to 1 */
    float HitFlashFraction = 0.0f;

    /** Seconds since the game started, for blinking */
    float ElapsedTime = 0.0f;

    /** Ore in the ship's hold */
    int32 CarriedOre = 0;

    /** Ore banked this run */
    int32 BankedOre = 0;

    /** The ore of the last bank, while its message shows */
    int32 LastBankedOre = 0;

    /** The run's score */
    int32 Score = 0;

    /** The best score of the session */
    int32 BestScore = 0;

    /** How the run ended, on the game-over screen */
    ERunEnd End = ERunEnd::None;

    /** True while the message of a bank shows */
    bool bJustBanked = false;

    /** True while the ship is in the base */
    bool bInBase = false;

    /** True while the ship is in the base and its oxygen is not full */
    bool bRefilling = false;

    /** True while the laser mines a rock */
    bool bMining = false;

    /** The keys of the Mine action while a rock is in range and not mined; empty otherwise */
    FString MineKeys;

    /** Radius of the base, in centimeters */
    float BaseRadius = 0.0f;

    /** Distance from the ship to the base, in centimeters */
    float BaseDistance = 0.0f;
};
