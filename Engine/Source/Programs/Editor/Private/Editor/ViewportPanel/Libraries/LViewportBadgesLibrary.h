#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/ViewportPanelTypes.h"

// The viewport's badge pictures for lights and cameras, painted in code at any size
class LViewportBadgesLibrary final
{
public: // Functions
    LViewportBadgesLibrary() = delete;

    /** The badge of Picture as an image Size pixels square, its corners clear */
    [[nodiscard]] static FImage MakeBadgeImage(EBadgePicture Picture, int32 Size);

private:
    /** The signed distance from a point in the badge's units to the edge of a shape: below zero inside */
    using FShape = TFunction<float(FVector2)>;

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

    /** Paints Color over Image where Distance is below zero, blending the edge */
    static void PaintBadge(FImage& Image, FColor Color, const FShape& Distance);
};
