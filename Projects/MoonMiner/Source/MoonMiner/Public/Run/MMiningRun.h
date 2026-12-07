#pragma once

#include "CoreMinimal.h"
#include "Run/Components/MiningComponents.h"
#include "Run/RunTypes.h"
#include "World/MWorld.h"

// One run of Moon Miner on a world, as a subsystem of the world: it makes the ship, the rocks,
// the debris and the base from the prefabs in the scene's Mining Run settings, holds the clock, the oxygen and the ore, and ends the run. The
// entities' behaviors steer them and mine; the 2D physics moves them. A run lies flat on the
// world's XY plane, seen from above; its 2D positions have X to the right and Y up
//
//     MMiningRun& Run = MMiningRun::AddSubsystems(World, Prefabs);
//     Run.Reset(Seed);
class MMiningRun final : public MSubsystem
{
public: // Functions
    /** A run on World, which makes its entities with Prefabs, and has none until Reset */
    MMiningRun(MWorld& InWorld, class MPrefabLibrary& InPrefabs);

    /** The debug drawing category of debris hits: where each hit the ship, and what it cost */
    static constexpr FStringView DebrisHitsCategory = "mining.hits";

    /** Adds the run to World, whose types make the 2D physics; returns the run */
    static MMiningRun& AddSubsystems(MWorld& World, class MPrefabLibrary& Prefabs);

    /** Counts the clocks down, uses oxygen outside the base, counts the time, and ends the run */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Starts a new run, replacing the entities of the last one. The same Seed gives the same field of rocks and debris. Fails when a prefab is missing */
    TResult<void> Reset(uint64 Seed);

    /** Gives the ship Controls for the next steps, instead of the player's */
    void SetControls(const FShipControls& Controls);

    /** Lets the ship read the player's controls, or holds it still */
    void SetPlayerControlled(bool bPlayer);

    /** True while the run goes on */
    [[nodiscard]] bool IsActive() const { return State.End == ERunEnd::None; }

    /** The ship, as its entity holds it now */
    [[nodiscard]] FShip GetShip() const;

    /** The rocks that still hold ore, in the order the rules handle them */
    [[nodiscard]] TArray<FOreRock> GetRocks() const;

    /** The debris pieces */
    [[nodiscard]] TArray<FDebris> GetDebris() const;

    /** The run's state */
    [[nodiscard]] const FMiningRunState& GetState() const { return State; }

    /** The scene's Mining Run settings, as the run read them at its last step */
    [[nodiscard]] const FMiningRunSettings& GetSettings() const { return Settings; }

    /** The base's entity */
    [[nodiscard]] MEntity GetBase() const { return State.Base; }

    /** The rock that the laser is mining, or nothing */
    [[nodiscard]] TOptional<FOreRock> GetMiningTarget() const;

    /** The entity of the rock that the laser is mining, or an invalid one */
    [[nodiscard]] MEntity GetMiningRock() const;

    /** The rock that the laser would mine, or nothing */
    [[nodiscard]] TOptional<FOreRock> GetRockInRange() const;

    /** The entity of the rock that the laser would mine: the nearest within range, the later one of two equally near; or an invalid one */
    [[nodiscard]] MEntity FindRockInRange() const;

    /** Oxygen left, from 0 to the settings' MaxOxygen */
    [[nodiscard]] float GetOxygen() const { return State.Oxygen; }

    /** Seconds left in the run */
    [[nodiscard]] float GetTimeLeft() const { return State.TimeLeft; }

    /** Ore in the ship, not banked yet */
    [[nodiscard]] int32 GetCarriedOre() const { return State.CarriedOre; }

    /** Ore brought to the base */
    [[nodiscard]] int32 GetBankedOre() const { return State.BankedOre; }

    /** The score: banked ore times the settings' ScorePerOre */
    [[nodiscard]] int32 GetScore() const { return State.BankedOre * Settings.ScorePerOre; }

    /** True while the ship is inside the base ring */
    [[nodiscard]] bool IsShipInBase() const;

    /** Why the run ended, or ERunEnd::None while it goes on */
    [[nodiscard]] ERunEnd GetEnd() const { return State.End; }

    /** Seconds left of the red flash after a debris hit */
    [[nodiscard]] float GetHitFlashTime() const { return State.HitFlashTime; }

    /** Seconds left of the banked-ore message */
    [[nodiscard]] float GetBankFlashTime() const { return State.BankFlashTime; }

    /** Ore in the last banking */
    [[nodiscard]] int32 GetLastBankedOre() const { return State.LastBankedOre; }

    /** Puts Ore mined from a rock into the ship */
    void AddCarriedOre(int32 Ore) { State.CarriedOre += Ore; }

    /** Takes a rock that ran out of ore out of the run, and destroys it */
    void RemoveRock(MEntity Rock);

    /** Lets Piece hit the ship, when the hit cooldown allows: it costs oxygen and pushes the two apart. True when it hit */
    bool HitShip(MEntity Piece);

    /** Refills oxygen for DeltaTime seconds, and banks the ore in the ship; returns the ore banked */
    int32 RefillAndBank(float DeltaTime);

private:
    /** Destroys the last run's entities, with their children */
    void DestroyEntities();

    /** The prefab of a rock of Size */
    [[nodiscard]] FAssetId GetRockPrefab(ERockSize Size) const;

    /** Reads each rock size's radius and ore from its prefab, smallest first. Fails when a prefab is missing */
    TResult<void> ReadRockSizes(float (&Radii)[RockSizeCount], int32 (&BaseOre)[RockSizeCount]) const;

    /** Makes the ship at the base, facing up */
    TResult<void> MakeShip(const struct FScenePlane& Plane);

    /** Makes the field's rocks, whose sizes have Radii and BaseOre */
    TResult<void> MakeRocks(const struct FScenePlane& Plane, const float (&Radii)[RockSizeCount], const int32 (&BaseOre)[RockSizeCount]);

    /** Makes the debris pieces */
    TResult<void> MakeDebris(const struct FScenePlane& Plane);

    /** Makes an entity from Prefab at Position and Angle, whose body moves at Velocity and turns at SpinRate radians per second */
    TResult<MEntity> MakeMover(FAssetId Prefab, const struct FScenePlane& Plane, FVector2 Position, float Angle, FVector2 Velocity, float SpinRate);

    /** Makes the four walls just outside the world's edge */
    void MakeWalls(const struct FScenePlane& Plane);

private: // Variables
    /** How thick the walls at the world's edge are, in centimeters */
    static constexpr float WallThickness = 200.0f;

    /** The world the run lives in */
    MWorld& World;

    /** The prefabs that the run's entities are made from */
    class MPrefabLibrary& Prefabs;

    /** The state of the current run */
    FMiningRunState State;

    /** The scene's Mining Run settings */
    FMiningRunSettings Settings;
};
