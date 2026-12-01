#pragma once

#include "CoreMinimal.h"

// Where the 2D world is seen from. World positions are in centimeters with Y pointing up;
// the camera maps them to screen pixels, where Y points down
//
//     FCamera2D Camera;
//     Camera.Center = ShipPosition;           // follow the ship
//     Camera.PixelsPerCentimeter = 0.5f;      // 1 meter is 50 pixels
//     Renderer.SetCamera(Camera);
struct FCamera2D final
{
public: // Functions
    /** The screen position, in pixels, of WorldPosition, for a viewport of ViewportSize pixels */
    [[nodiscard]] constexpr FVector2 WorldToScreen(FVector2 WorldPosition, FVector2 ViewportSize) const
    {
        return {
            (WorldPosition.X - Center.X) * PixelsPerCentimeter + ViewportSize.X * 0.5f,
            (Center.Y - WorldPosition.Y) * PixelsPerCentimeter + ViewportSize.Y * 0.5f,
        };
    }

    /** The world position, in centimeters, under ScreenPosition, for a viewport of ViewportSize pixels */
    [[nodiscard]] constexpr FVector2 ScreenToWorld(FVector2 ScreenPosition, FVector2 ViewportSize) const
    {
        return {
            Center.X + (ScreenPosition.X - ViewportSize.X * 0.5f) / PixelsPerCentimeter,
            Center.Y - (ScreenPosition.Y - ViewportSize.Y * 0.5f) / PixelsPerCentimeter,
        };
    }

    /** The size of the visible part of the world, in centimeters, for a viewport of ViewportSize pixels */
    [[nodiscard]] constexpr FVector2 GetVisibleWorldSize(FVector2 ViewportSize) const
    {
        return ViewportSize / PixelsPerCentimeter;
    }

public: // Variables
    /** The world position at the center of the screen, in centimeters */
    FVector2 Center;

    /** Zoom: screen pixels for each world centimeter */
    float PixelsPerCentimeter = 1.0f;
};
