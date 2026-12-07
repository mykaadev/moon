#pragma once

#include "CoreMinimal.h"

// Draws debug shapes: lines, circles and boxes on the scene's plane, 3D lines and points, and texts over the view.
//
//     FDebugShapes::Draw(Renderer, Frame.Plane, {.Kind = EDebugShape::Circle, .From = Center, .Radius = 50.0f});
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
     * center; a circle has 32 segments. Empty for other kinds
     */
    [[nodiscard]] static TArray<FVector> GetPlaneSegments(
        const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /**
     * Draws the texts among Shapes with Painter, centered where View, in the painter's points, shows them; none behind
     * the view, nor without a view
     */
    static void DrawTexts(TArrayView<const struct FDebugShape> Shapes, const TOptional<struct FCameraView>& View,
        const class SUIPainter& Painter, struct FUIFont Font);

    /** The Segments + 1 points around the unit circle, counterclockwise from +X; the last is the first again */
    [[nodiscard]] static TArray<FVector2> GetCirclePoints(int32 Segments);
};
