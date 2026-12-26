#pragma once

#include "Core/CoreMinimal.h"

// What part of a large content a canvas shows: the point in its middle, and how large
struct FUICanvasView final
{
    /** The point of the content in the middle of the canvas */
    FVector2 Center;

    /** The points of the canvas for each unit of the content */
    float Zoom = 1.0f;

    /** Where Point of the content is on a canvas of Room points */
    [[nodiscard]] FVector2 ToCanvas(FVector2 Point, FVector2 Room) const { return Room * 0.5f + (Point - Center) * Zoom; }

    /** The point of the content at Position on a canvas of Room points */
    [[nodiscard]] FVector2 ToContent(FVector2 Position, FVector2 Room) const { return Center + (Position - Room * 0.5f) * (1.0f / Zoom); }

    /** Sets the zoom so that what is at Position on a canvas of Room points stays there */
    void ZoomAt(FVector2 Position, FVector2 Room, float NewZoom);

    /** Moves the content by Delta points of the canvas */
    void Pan(FVector2 Delta) { Center = Center - Delta * (1.0f / Zoom); }
};
