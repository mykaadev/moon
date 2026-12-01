#include "Rendering/FCamera2D.h"

#include <doctest/doctest.h>

// Expected values worked out by hand: an 800x600 viewport has its center at pixel (400, 300)
TEST_CASE("FCamera2D maps the world to the screen with Y flipped")
{
    FCamera2D Camera;
    Camera.Center = {1000.0f, 500.0f};
    Camera.PixelsPerCentimeter = 0.5f;
    const FVector2 Viewport{800.0f, 600.0f};

    CHECK(Camera.WorldToScreen({1000.0f, 500.0f}, Viewport).Equals({400.0f, 300.0f}));

    // 200 cm right and 100 cm up is 100 pixels right and 50 pixels up the screen
    CHECK(Camera.WorldToScreen({1200.0f, 600.0f}, Viewport).Equals({500.0f, 250.0f}));

    CHECK(Camera.ScreenToWorld({500.0f, 250.0f}, Viewport).Equals({1200.0f, 600.0f}));
    CHECK(Camera.ScreenToWorld({0.0f, 0.0f}, Viewport).Equals({200.0f, 1100.0f}));
    CHECK(Camera.GetVisibleWorldSize(Viewport).Equals({1600.0f, 1200.0f}));
}
