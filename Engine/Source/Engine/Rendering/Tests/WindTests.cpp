#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "Rendering/Types/RenderingTypes.h"

#include <doctest/doctest.h>

// A breeze of Speed along X, of which Gusts comes and goes
static FRenderWind MakeWind(float Speed, float Gusts)
{
    FRenderWind Wind;
    Wind.Speed = Speed;
    Wind.Gusts = Gusts;
    return Wind;
}

TEST_CASE("The wind blows as fast as it says, with gusts that travel along with it")
{
    const FRenderWind Even = MakeWind(500.0f, 0.0f);
    CHECK(LWindFieldLibrary::GetVelocity(Even, FVector(3000.0f, -700.0f, 50.0f)) == FVector(500.0f, 0.0f, 0.0f));

    FRenderWind Wind = MakeWind(500.0f, 0.5f);
    float Least = 1.0e6f;
    float Most = 0.0f;
    for (int32 Step = 0; Step < 400; ++Step)
    {
        const float Speed = LWindFieldLibrary::GetVelocity(Wind, FVector(static_cast<float>(Step) * 250.0f - 50000.0f, 90.0f, 0.0f)).X;
        Least = LMathLibrary::Min(Least, Speed);
        Most = LMathLibrary::Max(Most, Speed);
    }
    CHECK(Least >= 250.0f);
    CHECK(Least < 350.0f);
    CHECK(Most <= 750.0f);
    CHECK(Most > 650.0f);

    // A gust that was here is 10 m on after the wind blew that far
    const float Before = LWindFieldLibrary::GetVelocity(Wind, FVector(1200.0f, 0.0f, 0.0f)).X;
    Wind.Drift = FVector2(1000.0f, 0.0f);
    CHECK(LWindFieldLibrary::GetVelocity(Wind, FVector(2200.0f, 0.0f, 0.0f)).X == doctest::Approx(Before));
}

TEST_CASE("What stands still in the wind has no reach, and what sways never reaches farther than in any wind")
{
    const FRenderWind Breeze = MakeWind(500.0f, 0.5f);
    CHECK(LWindFieldLibrary::GetReach(Breeze, FWindSway(), 500.0f) == 0.0f);
    CHECK(LWindFieldLibrary::GetFastest(Breeze, FWindSway(), 500.0f) == 0.0f);
    CHECK(LWindFieldLibrary::GetFarthest(FWindSway(), 500.0f) == 0.0f);

    FWindSway Tree;
    Tree.Bend = 2.0f;
    Tree.Flutter = 1.0f;
    const FRenderWind Storm = MakeWind(3000.0f, 1.0f);
    const float InBreeze = LWindFieldLibrary::GetReach(Breeze, Tree, 500.0f);
    const float InStorm = LWindFieldLibrary::GetReach(Storm, Tree, 500.0f);
    CHECK(InBreeze > 1.0f);
    CHECK(InStorm > 2.0f * InBreeze);
    CHECK(InStorm < LWindFieldLibrary::GetFarthest(Tree, 500.0f));
    CHECK(LWindFieldLibrary::GetReach(Breeze, Tree, 1000.0f) > 2.0f * InBreeze);

    // What hangs swings out by the same angle, however long it is
    FWindSway Sign;
    Sign.Bend = 20.0f;
    Sign.HeldAt = EWindHold::Top;
    CHECK(LWindFieldLibrary::GetReach(Breeze, Sign, 200.0f) == doctest::Approx(2.0f * LWindFieldLibrary::GetReach(Breeze, Sign, 100.0f)));
    CHECK(LWindFieldLibrary::GetFastest(Storm, Tree, 500.0f) > LWindFieldLibrary::GetFastest(Breeze, Tree, 500.0f));

    // Culling multiplies one number by the strength of the wind, which is never too little
    for (const FRenderWind& Wind : {MakeWind(100.0f, 0.0f), Breeze, Storm})
    {
        const float Strength = LWindFieldLibrary::GetMostStrength(Wind);
        CHECK(LWindFieldLibrary::GetFreeReach(Tree, 500.0f) * Strength >= LWindFieldLibrary::GetReach(Wind, Tree, 500.0f));
        CHECK(LWindFieldLibrary::GetFreeReach(Sign, 200.0f) * Strength >= LWindFieldLibrary::GetReach(Wind, Sign, 200.0f));
    }
}
