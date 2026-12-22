#include "Rendering/Library/FAntiAliasing.h"
#include "Rendering/RenderingTypes.h"

#include <doctest/doctest.h>

TEST_CASE("Engine.Rendering.AntiAliasing.Shift")
{
    // The places stay inside the pixel, are all different, and are spread around its middle
    FVector2 Sum;
    for (uint32 Frame = 0; Frame < FAntiAliasing::ShiftCount; ++Frame)
    {
        const FVector2 Shift = FAntiAliasing::GetShift(Frame);
        CHECK(FMath::Abs(Shift.X) < 0.5f);
        CHECK(FMath::Abs(Shift.Y) < 0.5f);
        for (uint32 Other = 0; Other < Frame; ++Other)
        {
            CHECK((Shift - FAntiAliasing::GetShift(Other)).Length() > 0.1f);
        }
        Sum = Sum + Shift;
        CHECK(FAntiAliasing::GetShift(Frame + FAntiAliasing::ShiftCount) == Shift);
    }
    CHECK(FMath::Abs(Sum.X) / static_cast<float>(FAntiAliasing::ShiftCount) < 0.1f);
    CHECK(FMath::Abs(Sum.Y) / static_cast<float>(FAntiAliasing::ShiftCount) < 0.1f);
}

TEST_CASE("Engine.Rendering.AntiAliasing.MovesPicture")
{
    // Every point moves by the same pixels, near or far, and keeps its depth
    const FVector2 Size = FVector2(1280.0f, 720.0f);
    const FVector2 Pixels = FVector2(0.25f, -0.375f);
    const FMatrix44 Straight = FSceneView().GetViewProjection(Size);
    const FMatrix44 Shifted = FAntiAliasing::Shift(Straight, Pixels, Size);
    const FVector Points[] = {
        FVector(100.0f, 0.0f, 0.0f), FVector(5000.0f, 900.0f, -300.0f), FVector(90000.0f, -40000.0f, 7000.0f)};
    for (const FVector& Point : Points)
    {
        const FVector Before = Straight.TransformPoint(Point);
        const FVector After = Shifted.TransformPoint(Point);
        CHECK((After.X - Before.X) * 0.5f * Size.X == doctest::Approx(Pixels.X).epsilon(0.01));
        CHECK((After.Y - Before.Y) * 0.5f * Size.Y == doctest::Approx(Pixels.Y).epsilon(0.01));
        CHECK(After.Z == doctest::Approx(Before.Z));
    }
}

TEST_CASE("Engine.Rendering.AntiAliasing.Share")
{
    // A new view averages its first frames evenly, then old frames fade out
    CHECK(FAntiAliasing::GetShare(0) == 1.0f);
    CHECK(FAntiAliasing::GetShare(1) == 0.5f);
    CHECK(FAntiAliasing::GetShare(3) == 0.25f);
    CHECK(FAntiAliasing::GetShare(100000) == FAntiAliasing::LeastShare);
}
