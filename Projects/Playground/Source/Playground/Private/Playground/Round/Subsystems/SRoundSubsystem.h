#pragma once

#include "Core/CoreMinimal.h"
#include "World/Objects/MWorld.h"
#include "World/Subsystems/SSubsystem.h"

// One round of the game, made per world: coins found, time and the on-screen hint
class SRoundSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the round with Types, so each world that plays makes one */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Counts the time until the round is finished */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Adds a coin to find */
    void AddCoin() { ++CoinCount; }

    /** Counts a coin as found */
    void CollectCoin() { ++CollectedCount; }

    /** Finishes the round when all coins are found. True when it finished now */
    bool Finish();

    /** Shows Text on the screen until HideHint gets the same one, or another one replaces it */
    void ShowHint(FStringView Text) { Hint = FString(Text); }

    /** Hides the hint when it is Text */
    void HideHint(FStringView Text);

    /** Shows Text at the top of the screen, such as a speed; empty for none */
    void SetStatus(FStringView Text) { Status = FString(Text); }

    /** How many coins there are */
    [[nodiscard]] int32 GetCoinCount() const { return CoinCount; }

    /** How many coins the player found */
    [[nodiscard]] int32 GetCollectedCount() const { return CollectedCount; }

    /** True when there is no coin left to find */
    [[nodiscard]] bool HasAllCoins() const { return CollectedCount >= CoinCount; }

    /** True after the player reached the goal with all coins */
    [[nodiscard]] bool IsFinished() const { return bFinished; }

    /** How long the round takes, in seconds */
    [[nodiscard]] float GetTime() const { return Time; }

    /** The hint to show; empty for none */
    [[nodiscard]] const FString& GetHint() const { return Hint; }

    /** What to show at the top of the screen; empty for nothing */
    [[nodiscard]] const FString& GetStatus() const { return Status; }

private: // Variables
    /** How many coins there are */
    int32 CoinCount = 0;

    /** How many coins the player found */
    int32 CollectedCount = 0;

    /** How long the round takes, in seconds */
    float Time = 0.0f;

    /** The hint to show; empty for none */
    FString Hint;

    /** What to show at the top of the screen; empty for nothing */
    FString Status;

    /** True after the player reached the goal with all coins */
    bool bFinished = false;
};
