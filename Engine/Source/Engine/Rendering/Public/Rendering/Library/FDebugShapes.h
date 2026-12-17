#pragma once

#include "CoreMinimal.h"

// Draws debug shapes: lines, circles and boxes on the scene's plane, 3D lines and points, and texts over the view.
//
//     for (const FDebugShape& Shape : Frame.DebugShapes)
//     {
//         FDebugShapes::Draw(Renderer, Frame.Plane, Shape);
//     }
class FDebugShapes final
{
public: // Functions
    FDebugShapes() = delete;

    /**
     * Draws Shape with Renderer, on Plane: with a 3D scene, a line, circle or box as 3D lines on the plane, over the
     * scene; texts are drawn by DrawTexts
     */
    static void Draw(class MRenderer& Renderer, const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /**
     * A line, circle or box shape as the ends of its 3D segments on Plane, two points per segment, at the depth of its
     * center; a circle has 32 segments. Empty for other types
     */
    [[nodiscard]] static TArray<FVector> GetPlaneSegments(
        const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /**
     * Draws the texts among Shapes with Canvas, centered where View, in the canvas's points, shows them; none behind
     * the view, nor without a view
     */
    static void DrawTexts(TArrayView<const struct FDebugShape> Shapes, const TOptional<struct FCameraView>& View,
        const class SUICanvas& Canvas, struct FUIFont Font);

    /** The Segments + 1 points around the unit circle, counterclockwise from +X; the last is the first again */
    [[nodiscard]] static TArray<FVector2> GetCirclePoints(int32 Segments);
};
