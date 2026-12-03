#include "Rendering/FCameraView.h"

#include <doctest/doctest.h>

// Expected values worked out by hand: an 800x600 picture has its center at pixel (400, 300)
TEST_CASE("A view facing a 2D plane maps plane positions to the picture with y flipped")
{
    const FCameraView View = FCameraView::FacingPlane(FScenePlane{}, {1000.0f, 500.0f}, 0.5f);
    const FVector2 Picture{800.0f, 600.0f};
    CHECK(View.GetPlaneCenter().Equals({1000.0f, 500.0f}));
    CHECK(View.PlaneToScreen({1000.0f, 500.0f}, Picture).Equals({400.0f, 300.0f}));

    // 200 cm right and 100 cm up is 100 pixels right and 50 pixels up the picture
    CHECK(View.PlaneToScreen({1200.0f, 600.0f}, Picture).Equals({500.0f, 250.0f}));
    CHECK(View.ScreenToPlane({500.0f, 250.0f}, Picture).Equals({1200.0f, 600.0f}));
    CHECK(View.ScreenToPlane({0.0f, 0.0f}, Picture).Equals({200.0f, 1100.0f}));
    CHECK(View.GetVisiblePlaneSize(Picture).Equals({1600.0f, 1200.0f}));

    // A world point projects where its plane position does
    CHECK(View.Project(FScenePlane{}.FromPlane({1200.0f, 600.0f}), Picture).Screen.Equals({500.0f, 250.0f}));
}

TEST_CASE("A view facing the side plane has world +Y to the right and +Z up")
{
    const FScenePlane Side{.Plane = EScenePlane::Side};
    const FCameraView View = FCameraView::FacingPlane(Side, {0.0f, 0.0f}, 1.0f);
    const FVector2 Picture{800.0f, 600.0f};
    CHECK(View.Project({0.0f, 100.0f, 50.0f}, Picture).Screen.Equals({500.0f, 250.0f}));
    CHECK(View.PlaneToScreen({100.0f, 50.0f}, Picture).Equals({500.0f, 250.0f}));
    CHECK(View.Project({300.0f, 0.0f, 0.0f}, Picture).Depth > 0.0f);
}

TEST_CASE("A perspective view draws farther points nearer the center, and its rays go through the pixels")
{
    const FCameraView View = FCameraView::Perspective({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 1.0f);
    const FVector2 Picture{800.0f, 600.0f};
    const FCameraPoint Near = View.Project({100.0f, 50.0f, 0.0f}, Picture);
    const FCameraPoint Far = View.Project({200.0f, 50.0f, 0.0f}, Picture);
    CHECK(Near.Depth == doctest::Approx(100.0f));
    CHECK(Near.Screen.X == doctest::Approx(400.0f + 600.0f * 0.5f));
    CHECK(Far.Screen.X == doctest::Approx(400.0f + 600.0f * 0.25f));
    CHECK(View.Project({-100.0f, 0.0f, 0.0f}, Picture).Depth < 0.0f);

    const FVector Ray = View.GetRayDirection(Near.Screen, Picture);
    CHECK(Ray.Equals(FVector{100.0f, 50.0f, 0.0f}.GetSafeNormal(), 1.0e-4f));
    CHECK(View.GetRayStart(Near.Screen, Picture).Equals(FVector::Zero()));
}
