#include "MiningAutopilot.h"
#include "MiningRun.h"

#include <doctest/doctest.h>

// The expected numbers come from the tuning table in Docs/GameDesign.md

static constexpr float StepTime = 1.0f / 60.0f;

// Steps Run for Seconds with the same controls
static void StepFor(FMiningRun& Run, const FShipControls& Controls, float Seconds)
{
    const int32 Steps = static_cast<int32>(Seconds / StepTime + 0.5f);
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        Run.Step(Controls, StepTime);
    }
}

// Flies the ship out of the base ring and stops it there
static void LeaveBaseAndStop(FMiningRun& Run)
{
    FShipControls Thrust;
    Thrust.bThrust = true;
    while (Run.IsShipInBase())
    {
        Run.Step(Thrust, StepTime);
    }
    FShipControls Brake;
    Brake.bBrake = true;
    StepFor(Run, Brake, 1.0f);
    REQUIRE(Run.GetShip().Velocity.IsNearlyZero());
}

TEST_CASE("The same seed gives the same field")
{
    FMiningRun First;
    FMiningRun Second;
    First.Reset(7);
    Second.Reset(7);
    REQUIRE(First.GetRocks().Num() == Second.GetRocks().Num());
    for (int32 Index = 0; Index < First.GetRocks().Num(); ++Index)
    {
        CHECK(First.GetRocks()[Index].Position == Second.GetRocks()[Index].Position);
        CHECK(First.GetRocks()[Index].Ore == Second.GetRocks()[Index].Ore);
    }

    FMiningRun Other;
    Other.Reset(8);
    CHECK(Other.GetRocks()[0].Position != First.GetRocks()[0].Position);
}

TEST_CASE("A run starts with full oxygen, three minutes and the ship at the base")
{
    FMiningRun Run;
    Run.Reset(1);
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
    FMiningRun Run;
    Run.Reset(1);
    LeaveBaseAndStop(Run);

    const float Before = Run.GetOxygen();
    StepFor(Run, FShipControls(), 2.0f);
    REQUIRE(Run.GetHitFlashTime() == 0.0f);
    CHECK(Before - Run.GetOxygen() == doctest::Approx(5.0f).epsilon(0.01));
}

TEST_CASE("Oxygen running out ends the run")
{
    FMiningRun Run;
    Run.Reset(1);

    // A debris hit can push the ship back into the base, so the ship leaves again each time
    for (int32 Step = 0; Step < 120 * 60 && Run.GetEnd() == ERunEnd::None; ++Step)
    {
        FShipControls Controls;
        Controls.bThrust = Run.IsShipInBase();
        Controls.bBrake = !Run.IsShipInBase();
        Run.Step(Controls, StepTime);
    }
    CHECK(Run.GetOxygen() == 0.0f);
    CHECK(Run.GetEnd() == ERunEnd::OutOfOxygen);
}

TEST_CASE("Inside the base the oxygen holds, and the run ends after 180 seconds")
{
    FMiningRun Run;
    Run.Reset(1);
    StepFor(Run, FShipControls(), 179.5f);
    CHECK(Run.GetEnd() == ERunEnd::None);
    CHECK(Run.GetOxygen() == doctest::Approx(100.0f));
    StepFor(Run, FShipControls(), 1.0f);
    CHECK(Run.GetEnd() == ERunEnd::OutOfTime);
}

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("A whole run with the autopilot mines ore, banks it, and scores 10 for each banked ore")
{
    FMiningRun Run;
    Run.Reset(3);
    int32 MostCarried = 0;
    while (Run.GetEnd() == ERunEnd::None)
    {
        Run.Step(FMiningAutopilot::Decide(Run), StepTime);
        MostCarried = FMath::Max(MostCarried, Run.GetCarriedOre());
    }
    CHECK(MostCarried > 0);
    CHECK(Run.GetBankedOre() > 0);
    CHECK(Run.GetScore() == Run.GetBankedOre() * 10);
    CHECK(Run.GetCarriedOre() == 0);
}
#endif
