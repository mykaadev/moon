#pragma once

#include "CoreMinimal.h"

// A direction the editor's viewport looks from
enum class EEditorView : uint8
{
    Perspective,
    Top,
    Bottom,
    Front,
    Back,
    Right,
    Left,
};

// A point of the world on the viewport's picture
struct FViewPoint final
{
    /** Where it is, in pixels of the picture */
    FVector2 Screen;

    /** How far in front of the camera it is; not above 0 for a point behind it */
    float Depth = 0.0f;
};

// The camera of the editor's viewport: one of the six orthographic views along the world's
// axes, or a perspective view that orbits a target. Top looks down the world's Z axis with
// world +X up and +Y to the right, as the 2D plane of a top-down scene; Front looks along
// +X, with +Y to the right and +Z up
//
//     const FViewPoint Point = View.Project(Location, PictureSize);
class FEditorViewCamera final
{
public: // Functions
    /** True for the six views along the axes */
    [[nodiscard]] bool IsOrthographic() const { return View != EEditorView::Perspective; }

    /** The world point at the picture point Screen: on the plane through Target that faces the camera, or on the ground for the perspective view */
    [[nodiscard]] FVector Unproject(FVector2 Screen, FVector2 PictureSize) const;

    /** Where the world point Location shows in a picture of PictureSize pixels */
    [[nodiscard]] FViewPoint Project(const FVector& Location, FVector2 PictureSize) const;

    /** Moves the view by Delta pixels of the picture, as a drag does */
    void Pan(FVector2 Delta);

    /** Zooms by Steps of the wheel, keeping the world point under ScreenPoint where it is in the orthographic views */
    void Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize);

    /** Turns the perspective view by Delta pixels of a drag */
    void Orbit(FVector2 Delta);

    /** The direction the camera looks */
    [[nodiscard]] FVector GetForward() const;

    /** The direction of the picture's right */
    [[nodiscard]] FVector GetRight() const;

    /** The direction of the picture's top */
    [[nodiscard]] FVector GetUp() const;

    /** The name of the view, such as "Top" */
    [[nodiscard]] static FStringView GetName(EEditorView View);

    /** The view's key, such as "7" for Top */
    [[nodiscard]] static FStringView GetShortcut(EEditorView View);

public: // Variables
    /** The direction it looks from */
    EEditorView View = EEditorView::Top;

    /** The point the view centers on and orbits around */
    FVector Target{};

    /** In the orthographic views, the pixels of the picture per centimeter */
    float PixelsPerCentimeter = 0.1f;

    /** In the perspective view, the turn around the world's Z axis, in degrees */
    float Yaw = -35.0f;

    /** In the perspective view, how far the camera looks down, in degrees */
    float Pitch = 30.0f;

    /** In the perspective view, how far the camera is from Target, in centimeters */
    float Distance = 3000.0f;

    /** In the perspective view, the focal length in pixels for each pixel of the picture's height */
    static constexpr float FocalPerHeight = 0.9f;
};
