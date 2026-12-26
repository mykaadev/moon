#pragma once

#include "Core/CoreMinimal.h"

// Draws debug shapes: lines, circles, boxes, 3D lines, points and texts
class LDebugShapesLibrary final
{
public: // Functions
    LDebugShapesLibrary() = delete;

    /** Draws Shape on Plane with Renderer; texts are drawn by DrawTexts */
    static void Draw(class MRenderer& Renderer, const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /** The 3D segment ends of a line, circle or box on Plane; empty for other types */
    [[nodiscard]] static TArray<FVector> GetPlaneSegments(
        const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /** Draws the texts among Shapes with Canvas, centered where View shows them */
    static void DrawTexts(TArrayView<const struct FDebugShape> Shapes, const TOptional<struct FCameraView>& View,
        const class WUICanvasWidget& Canvas, struct FUIFont Font);

    /** The Segments + 1 points around the unit circle, counterclockwise from +X */
    [[nodiscard]] static TArray<FVector2> GetCirclePoints(int32 Segments);
};
