#include "Rendering/Libraries/LPosedDetailLibrary.h"
#include "Rendering/Types/FDrawList.h"

#include <doctest/doctest.h>

TEST_CASE("A character needs corners while a view shows it or its shadow")
{
    FDrawScene Scene;
    Scene.ViewportSize = FVector2(1000.0f, 1000.0f);
    Scene.View.SunDirection = FVector(1.0f, 0.0f, -1.0f);
    Scene.View.bSunShadows = true;
    Scene.ViewProjection = Scene.View.GetViewProjection(Scene.ViewportSize);
    const FPosedView View = LPosedDetailLibrary::MakeView(Scene);
    const auto GetNeeded = [&View](const FVector& Place, bool bShadow) { return LPosedDetailLibrary::GetNeededError(View, FDetailValues(), Place, 100.0f, bShadow); };

    // Far away it needs less, and behind the camera nothing
    const float Near = GetNeeded(FVector(500.0f, 0.0f, 0.0f), false);
    const float Far = GetNeeded(FVector(5000.0f, 0.0f, 0.0f), false);
    CHECK(Near > 0.0f);
    CHECK(Far > Near * 5.0f);
    CHECK(GetNeeded(FVector(-500.0f, 0.0f, 0.0f), false) == LMathLibrary::MaxFloat);

    // Behind the camera its shadow can fall into the view, but not when the light takes it away, nor farther than shadows reach
    CHECK(GetNeeded(FVector(-500.0f, 0.0f, 500.0f), true) < LMathLibrary::MaxFloat);
    CHECK(GetNeeded(FVector(-500.0f, 0.0f, -3000.0f), true) == LMathLibrary::MaxFloat);
    CHECK(GetNeeded(FVector(0.0f, 500000.0f, 0.0f), true) == LMathLibrary::MaxFloat);
}
