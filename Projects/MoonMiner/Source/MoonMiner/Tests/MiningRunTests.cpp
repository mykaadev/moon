#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Autopilot/Library/FMiningAutopilot.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Run/MMiningRun.h"
#include "Scenes/Library/FScene.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// The expected numbers come from the tuning table in Docs/GameDesign.md

static constexpr float StepTime = 1.0f / 60.0f;

// A run on a world of its own, which the test steps, as the application steps the game's
class FTestRun final
{
public: // Functions
    /** A world with the Moon scene and a run on it, made from the project's prefabs */
    FTestRun()
    {
        const FString Content = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().GetRegistry<MAssetTypes>());
        REQUIRE(Created.IsOk());
        Assets = Created.StealValue();
        Session.Seed(*Assets);
        Session.Seed(Types);
        Prefabs = &Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
        Session.Start();
        World = MWorld::Create(&Types);
        REQUIRE(FScene::Load(*World, Types, FPath::Combine(Content, "Scenes/Moon/Moon.scene"), Prefabs).IsOk());
        Run = &MMiningRun::AddSubsystems(*World, *Prefabs);
    }

    /** Takes one fixed step with Controls */
    void Step(const FShipControls& Controls)
    {
        Run->SetControls(Controls);
        World->FixedUpdate(StepTime);
    }

public: // Variables
    /** The registries the linked modules filled */
    TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();

    /** The game's types, which the game's module registered */
    MComponentRegistry& Types = Registries->GetRegistry<MComponentRegistry>();

    /** The project's content */
    TUniquePtr<MAssetRegistry> Assets;

    /** The project's assets and types, and the prefab library that finds them */
    MSession Session;

    /** The project's prefabs, a subsystem of the session */
    MPrefabLibrary* Prefabs = nullptr;

    /** The world */
    TUniquePtr<MWorld> World;

    /** The run on it */
    MMiningRun* Run = nullptr;
};

// Steps Test for Seconds with the same controls
static void StepFor(FTestRun& Test, const FShipControls& Controls, float Seconds)
{
    const int32 Steps = static_cast<int32>(Seconds / StepTime + 0.5f);
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        Test.Step(Controls);
    }
}

// Flies the ship out of the base ring and stops it there
static void LeaveBaseAndStop(FTestRun& Test)
{
    FShipControls Thrust;
    Thrust.bThrust = true;
    while (Test.Run->IsShipInBase())
    {
        Test.Step(Thrust);
    }
    FShipControls Brake;
    Brake.bBrake = true;
    StepFor(Test, Brake, 1.0f);
    REQUIRE(Test.Run->GetShip().Velocity.IsNearlyZero());
}

TEST_CASE("The same seed gives the same field")
{
    FTestRun FirstTest;
    FTestRun SecondTest;
    MMiningRun& First = *FirstTest.Run;
    MMiningRun& Second = *SecondTest.Run;
    REQUIRE(First.Reset(7).IsOk());
    REQUIRE(Second.Reset(7).IsOk());
    REQUIRE(First.GetRocks().Num() == Second.GetRocks().Num());
    for (int32 Index = 0; Index < First.GetRocks().Num(); ++Index)
    {
        CHECK(First.GetRocks()[Index].Position == Second.GetRocks()[Index].Position);
        CHECK(First.GetRocks()[Index].Ore == Second.GetRocks()[Index].Ore);
    }

    FTestRun OtherTest;
    MMiningRun& Other = *OtherTest.Run;
    REQUIRE(Other.Reset(8).IsOk());
    CHECK(Other.GetRocks()[0].Position != First.GetRocks()[0].Position);
}

TEST_CASE("A run starts with full oxygen, three minutes and the ship at the base")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());
    CHECK(Run.GetOxygen() == doctest::Approx(100.0f));
    CHECK(Run.GetTimeLeft() == doctest::Approx(180.0f));
    CHECK(Run.IsShipInBase());
    for (const FOreRock& Rock : Run.GetRocks())
    {
        CHECK(Rock.Position.Length() > 350.0f + Rock.Radius);
        CHECK(Rock.Ore > 0);
    }
}

TEST_CASE("Oxygen drops by 2.5 each second outside the base")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());
    LeaveBaseAndStop(Test);

    const float Before = Run.GetOxygen();
    StepFor(Test, FShipControls(), 2.0f);
    REQUIRE(Run.GetHitFlashTime() == 0.0f);
    CHECK(Before - Run.GetOxygen() == doctest::Approx(5.0f).epsilon(0.01));
}

TEST_CASE("The infinite oxygen cheat is a setting that the rules read in play")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());
    LeaveBaseAndStop(Test);

    MEntity Settings = FScene::FindSettings(*Test.World);
    REQUIRE(Settings.IsValid());
    Settings.EditComponent<FMiningRunSettings>().bInfiniteOxygen = true;
    Test.Step(FShipControls());
    const float Before = Run.GetOxygen();
    StepFor(Test, FShipControls(), 2.0f);
    CHECK(Run.GetOxygen() == Before);

    Settings.EditComponent<FMiningRunSettings>().bInfiniteOxygen = false;
    StepFor(Test, FShipControls(), 2.0f);
    CHECK(Run.GetOxygen() < Before);
}

TEST_CASE("The ship's three thruster flames show while it thrusts and turns, and a side puff lingers")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());
    const MEntity Look = Run.GetState().Ship.FindChild("Look");
    const MEntity Flame = Look.FindChild("Flame");
    const MEntity LeftPuff = Look.FindChild("LeftPuff");
    const MEntity RightPuff = Look.FindChild("RightPuff");
    REQUIRE(Flame.IsValid());
    REQUIRE(LeftPuff.IsValid());
    REQUIRE(RightPuff.IsValid());
    const auto IsShown = [](MEntity Entity)
    {
        return Entity.GetComponent<FSpriteComponent>().bVisible;
    };

    Test.Step({.bThrust = true});
    Test.World->Update(StepTime);
    CHECK(IsShown(Flame));
    CHECK_FALSE(IsShown(LeftPuff));
    CHECK_FALSE(IsShown(RightPuff));

    // Turning left fires the right side; the puff stays a moment after
    Test.Step({.Turn = 1.0f});
    Test.World->Update(StepTime);
    CHECK_FALSE(IsShown(Flame));
    CHECK(IsShown(RightPuff));
    CHECK_FALSE(IsShown(LeftPuff));
    Test.Step(FShipControls());
    Test.World->Update(0.05f);
    CHECK(IsShown(RightPuff));
    Test.World->Update(0.1f);
    CHECK_FALSE(IsShown(RightPuff));

    Test.Step({.Turn = -1.0f});
    Test.World->Update(StepTime);
    CHECK(IsShown(LeftPuff));
}

TEST_CASE("Oxygen running out ends the run")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());

    // A debris hit can push the ship back into the base, so the ship leaves again each time
    for (int32 Step = 0; Step < 120 * 60 && Run.GetEnd() == ERunEnd::None; ++Step)
    {
        FShipControls Controls;
        Controls.bThrust = Run.IsShipInBase();
        Controls.bBrake = !Run.IsShipInBase();
        Test.Step(Controls);
    }
    CHECK(Run.GetOxygen() == 0.0f);
    CHECK(Run.GetEnd() == ERunEnd::OutOfOxygen);
}

TEST_CASE("Inside the base the oxygen holds, and the run ends after 180 seconds")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());
    StepFor(Test, FShipControls(), 179.5f);
    CHECK(Run.GetEnd() == ERunEnd::None);
    CHECK(Run.GetOxygen() == doctest::Approx(100.0f));
    StepFor(Test, FShipControls(), 1.0f);
    CHECK(Run.GetEnd() == ERunEnd::OutOfTime);
}

TEST_CASE("A whole run with the autopilot mines ore, banks it, and scores 10 for each banked ore")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(3).IsOk());
    int32 MostCarried = 0;
    while (Run.GetEnd() == ERunEnd::None)
    {
        Test.Step(FMiningAutopilot::Decide(Run));
        MostCarried = FMath::Max(MostCarried, Run.GetCarriedOre());
    }
    CHECK(MostCarried > 0);
    CHECK(Run.GetBankedOre() > 0);
    CHECK(Run.GetScore() == Run.GetBankedOre() * 10);
    CHECK(Run.GetCarriedOre() == 0);
}

// What one autopilot run ends with, to prove that a change to the code leaves the game the same
struct FRecordedRun final
{
    /** The seed of the run */
    uint64 Seed = 0;

    /** Fixed steps until the run ended */
    int32 Steps = 0;

    /** Ore brought to the base */
    int32 BankedOre = 0;

    /** Why the run ended */
    ERunEnd End = ERunEnd::None;

    /** Oxygen left, exactly */
    float Oxygen = 0.0f;

    /** Where the ship was, exactly */
    FVector2 ShipPosition;
};

// Runs the autopilot from Seed to the end of the run
static FRecordedRun RecordRun(uint64 Seed)
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(Seed).IsOk());
    FRecordedRun Record;
    Record.Seed = Seed;
    while (Run.GetEnd() == ERunEnd::None)
    {
        Test.Step(FMiningAutopilot::Decide(Run));
        ++Record.Steps;
    }
    Record.BankedOre = Run.GetBankedOre();
    Record.End = Run.GetEnd();
    Record.Oxygen = Run.GetOxygen();
    Record.ShipPosition = Run.GetShip().Position;
    return Record;
}

TEST_CASE("The autopilot ends five seeded runs exactly as recorded")
{
    // Recorded when the run moved onto the 2D physics. Floats are compared exactly: the same
    // arithmetic in the same order gives the same bits in every build, the physics' included
    static const FRecordedRun Recorded[] = {
        {1, 10800, 144, ERunEnd::OutOfTime, 42.716328f, {1081.4193f, 2966.1338f}},
        {2, 5567, 40, ERunEnd::OutOfOxygen, 0.0f, {-396.7752f, -86.930916f}},
        {3, 10800, 131, ERunEnd::OutOfTime, 33.74497f, {-235.82144f, -1063.9524f}},
        {4, 9960, 110, ERunEnd::OutOfOxygen, 0.0f, {-453.8787f, 10.937746f}},
        {5, 10800, 133, ERunEnd::OutOfTime, 50.934013f, {1373.7438f, 9.867642f}},
    };
    for (const FRecordedRun& Expected : Recorded)
    {
        CAPTURE(Expected.Seed);
        const FRecordedRun Actual = RecordRun(Expected.Seed);
        CHECK(Actual.Steps == Expected.Steps);
        CHECK(Actual.BankedOre == Expected.BankedOre);
        CHECK(Actual.End == Expected.End);
        CHECK(Actual.Oxygen == Expected.Oxygen);
        CHECK(Actual.ShipPosition.X == Expected.ShipPosition.X);
        CHECK(Actual.ShipPosition.Y == Expected.ShipPosition.Y);
    }
}
