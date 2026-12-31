#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FScenePlane.h"

// Where a point of the world shows in a picture, and how far in front it is
struct FCameraPoint final
{
    /** Where it is, in pixels of the picture */
    FVector2 Screen;

    /** How far in front of the view it is; not above 0 for a point behind it */
    float Depth = 0.0f;
};

// Where a picture of the world is seen from: a place, three directions and a projection
struct FCameraView final
{
public: // Functions
    /** An orthographic view of Plane centered on the 2D position Center */
    [[nodiscard]] static FCameraView FacingPlane(const FScenePlane& Plane, FVector2 Center, float PixelsPerCentimeter);

    /** An orthographic view centered on Center, looking along Forward */
    [[nodiscard]] static FCameraView Orthographic(const FVector& Center, const FVector& Forward, const FVector& Right,
        const FVector& Up, float PixelsPerCentimeter);

    /** A perspective view from Eye along Forward; focal length is FocalPerHeight times the height */
    [[nodiscard]] static FCameraView Perspective(
        const FVector& Eye, const FVector& Forward, const FVector& Right, const FVector& Up, float FocalPerHeight);

    /** Where the world point Point shows in a picture of PictureSize pixels */
    [[nodiscard]] FCameraPoint Project(const FVector& Point, FVector2 PictureSize) const;

    /** The world point Point in the clip space of a picture of PictureSize pixels: how far right, how far down, and what both are divided by.
     * It moves evenly along a line, in perspective too */
    [[nodiscard]] FVector ToClip(const FVector& Point, FVector2 PictureSize) const;

    /** Where the line of sight through picture point Screen starts */
    [[nodiscard]] FVector GetRayStart(FVector2 Screen, FVector2 PictureSize) const;

    /** The direction of the line of sight through the picture point Screen, of length 1 */
    [[nodiscard]] FVector GetRayDirection(FVector2 Screen, FVector2 PictureSize) const;

    /** Where 2D Position shows in a picture of PictureSize pixels; orthographic views */
    [[nodiscard]] FVector2 PlaneToScreen(FVector2 Position, FVector2 PictureSize) const;

    /** The 2D position, along the view's right and up, under the picture point Screen */
    [[nodiscard]] FVector2 ScreenToPlane(FVector2 Screen, FVector2 PictureSize) const;

    /** The 2D position, along the view's right and up, at the picture's center */
    [[nodiscard]] FVector2 GetPlaneCenter() const;

public: // Variables
    /** The eye of a perspective view; the center of an orthographic one */
    FVector Location;

    /** The direction into the picture, its right and its top, each of length 1 */
    FVector Forward = FVector(0.0f, 0.0f, -1.0f);
    FVector Right = FVector(0.0f, 1.0f, 0.0f);
    FVector Up = FVector(1.0f, 0.0f, 0.0f);

    /** True for an orthographic view */
    bool bOrthographic = true;

    /** In an orthographic view, the pixels of the picture per centimeter */
    float PixelsPerCentimeter = 1.0f;

    /** In a perspective view, the focal length in pixels for each pixel of the picture's height */
    float FocalPerHeight = 0.9f;

    /** What an orthographic view adds to depths, so that everything it sees is in front of it */
    static constexpr float OrthographicDepth = 1.0e6f;
};
