#include "ProceduralContent/Carving/Libraries/LTubesLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("A walk runs its length in steps, stays level without a pitch, and narrows at its ends")
{
    FTubeSettings Settings;
    Settings.Length = 10000.0f;
    Settings.Step = 250.0f;
    const TArray<FTubePoint> Tube = LTubesLibrary::Walk(FVector(0.0f, 0.0f, 500.0f), FVector::Forward(), Settings, 3);
    REQUIRE(Tube.Num() == 41);
    float Walked = 0.0f;
    for (int32 Index = 0; Index < Tube.Num(); ++Index)
    {
        REQUIRE(Tube[Index].Location.Z == doctest::Approx(500.0f));
        if (Index > 0)
        {
            Walked += (Tube[Index].Location - Tube[Index - 1].Location).Length();
        }
    }
    CHECK(Walked == doctest::Approx(10000.0f).epsilon(0.001));
    CHECK(Tube[0].Radius == 0.0f);
    CHECK(Tube.Last().Radius == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(Tube[20].Radius > 300.0f * 0.6f);

    // It wanders, but the same seed walks the same way
    CHECK(Tube.Last().Location.Y != 0.0f);
    const TArray<FTubePoint> Again = LTubesLibrary::Walk(FVector(0.0f, 0.0f, 500.0f), FVector::Forward(), Settings, 3);
    CHECK(Again.Last().Location == Tube.Last().Location);
}

TEST_CASE("A steer bends the walk toward where it points, and a stop ends it early")
{
    FTubeSettings Settings;
    Settings.Length = 20000.0f;
    Settings.Turn = 0.0f;
    Settings.Steering = 10.0f;
    const FTubeSteer Right = [](const FVector&) { return FVector::Right(); };
    const TArray<FTubePoint> Tube = LTubesLibrary::Walk(FVector::Zero(), FVector::Forward(), Settings, 1, Right);
    const FVector Last = Tube.Last().Location - Tube[Tube.Num() - 2].Location;
    CHECK(Last.GetSafeNormal().Y > 0.99f);

    const FTubeContinue Short = [](const FTubePoint& Point) { return Point.Location.X < 1000.0f; };
    const TArray<FTubePoint> Stopped = LTubesLibrary::Walk(FVector::Zero(), FVector::Forward(), Settings, 1, {}, Short);
    CHECK(Stopped.Num() == 6);
    CHECK(Stopped.Last().Location.X >= 1000.0f);
}

TEST_CASE("Distances are below 0 inside a tube and grow outside it, also seen from above")
{
    TArray<FTubePoint> Tube;
    FTubePoint Start;
    Start.Location = FVector(0.0f, 0.0f, 0.0f);
    Start.Radius = 100.0f;
    FTubePoint End;
    End.Location = FVector(1000.0f, 0.0f, 0.0f);
    End.Radius = 300.0f;
    Tube.Add(Start);
    Tube.Add(End);
    CHECK(LTubesLibrary::GetDistance(Tube, FVector(500.0f, 0.0f, 0.0f)) == doctest::Approx(-200.0f));
    CHECK(LTubesLibrary::GetDistance(Tube, FVector(500.0f, 400.0f, 0.0f)) == doctest::Approx(200.0f));
    const FTubeNearest Nearest = LTubesLibrary::FindNearest(Tube, FVector(250.0f, 50.0f, 0.0f));
    CHECK(Nearest.Along == doctest::Approx(250.0f));
    CHECK(Nearest.Radius == doctest::Approx(150.0f));
    CHECK(Nearest.Middle.X == doctest::Approx(250.0f));
    CHECK(LTubesLibrary::FindNearestFlat(Tube, FVector2(500.0f, 0.0f)).Distance == doctest::Approx(-200.0f));
    const TArray<FTubePoint> Empty;
    CHECK(LTubesLibrary::GetDistance(Empty, FVector::Zero()) > 1.0e20f);

    FVector Low;
    FVector High;
    LTubesLibrary::GetBounds(Tube, Low, High);
    CHECK(Low == FVector(-100.0f, -300.0f, -300.0f));
    CHECK(High == FVector(1300.0f, 300.0f, 300.0f));
}
