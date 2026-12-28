#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"

// The round badges that mark entities in the viewport, painted in code at any size. A badge is 24 units wide, with its middle at 0, and Y goes down
class LBadgesLibrary final
{
public: // Functions
    LBadgesLibrary() = delete;

    /** The signed distance from a point of the badge to the edge of a shape: below 0 inside */
    using FShape = TFunction<float(FVector2)>;

    /** A badge that PaintContent paints on its dark disc in a light ring, as an image Size pixels square with clear corners */
    [[nodiscard]] static FImage MakeBadge(int32 Size, const TFunction<void(FImage&)>& PaintContent);

    /** The white ring around a selected badge, as an image Size pixels square */
    [[nodiscard]] static FImage MakeRing(int32 Size);

    /** Paints Color over Image where Shape is */
    static void Paint(FImage& Image, FColor Color, const FShape& Shape);

    /** A disc of Radius around Center */
    [[nodiscard]] static FShape Circle(FVector2 Center, float Radius);

    /** A box from Min to Max */
    [[nodiscard]] static FShape Box(FVector2 Min, FVector2 Max);

    /** A line Width wide from From to To, with round ends */
    [[nodiscard]] static FShape Segment(FVector2 From, FVector2 To, float Width);

    /** The convex shape with Corners, in either order round */
    [[nodiscard]] static FShape Convex(TArray<FVector2> Corners);

    /** The edge of Shape, HalfWidth either side of it */
    [[nodiscard]] static FShape Outline(FShape Shape, float HalfWidth);
};
