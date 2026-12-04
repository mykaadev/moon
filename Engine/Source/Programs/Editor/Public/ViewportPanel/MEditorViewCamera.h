#pragma once

#include "CoreMinimal.h"
#include "Math/FQuat.h"
#include "Rendering/FCameraView.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// The camera of the editor's viewport: one of the six orthographic views along the world's
// axes, or a perspective view that looks at a target from a distance, which orbits it, turns
// around its own eye and flies. Top looks down the world's Z axis with world +X up and +Y to
// the right, as the 2D plane of a top-down scene; Front looks along +X, with +Y to the right
// and +Z up
//
//     const FCameraPoint Point = View.Project(Location, PictureSize);
class MEditorViewCamera final
{
public: // Functions
    /** True for the six views along the axes */
    [[nodiscard]] bool IsOrthographic() const { return View != EEditorView::Perspective; }

    /** The view it gives: orthographic along its axis, or perspective from its orbit */
    [[nodiscard]] FCameraView GetCameraView() const;

    /** The world point at the picture point Screen: on the plane through Target that faces the camera, or on the ground for the perspective view */
    [[nodiscard]] FVector Unproject(FVector2 Screen, FVector2 PictureSize) const;

    /** The world point at the picture point Screen on the ground, the plane Z = 0, in the perspective view; Unproject's point in the orthographic views or when the line of sight misses the ground */
    [[nodiscard]] FVector UnprojectToGround(FVector2 Screen, FVector2 PictureSize) const;

    /** Where the world point Location shows in a picture of PictureSize pixels */
    [[nodiscard]] FCameraPoint Project(const FVector& Location, FVector2 PictureSize) const;

    /** Moves the view by Delta pixels of a picture PictureSize pixels large, as a drag does: the point at the target follows the mouse */
    void Pan(FVector2 Delta, FVector2 PictureSize);

    /** Zooms by Steps of the wheel, keeping the world point under ScreenPoint where it is in the orthographic views; in perspective the eye moves toward the target, and on through it */
    void Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize);

    /** Turns the perspective view around its target by Delta pixels of a drag */
    void Orbit(FVector2 Delta);

    /** Turns the perspective view around its own eye by Delta pixels of a drag, as mouse look does */
    void Look(FVector2 Delta);

    /** Moves the perspective view's eye and target for Seconds at FlySpeed: Move.X along the view, Move.Y to its right and Move.Z up the world's Z axis, each from -1 to 1 */
    void Fly(const FVector& Move, float Seconds);

    /** Makes flying faster or slower by Steps of the wheel */
    void ChangeFlySpeed(float Steps);

    /** Looks at the box from Min to Max from the same direction, near enough that all of it fills most of a picture PictureSize pixels large */
    void Frame(const FVector& Min, const FVector& Max, FVector2 PictureSize);

    /** Looks in perspective from Eye along Forward, as a camera placed there sees */
    void LookFrom(const FVector& Eye, const FVector& Forward);

    /** Looks from NewView. Between perspective and orthographic, things at the target keep their size in a picture PictureSize pixels large */
    void SwitchView(EEditorView NewView, FVector2 PictureSize);

    /** Where the eye is: Distance behind the target in perspective, the target itself in the orthographic views */
    [[nodiscard]] FVector GetEye() const;

    /** The turn whose forward, right and up axes are the view's, as a 3D scene is seen through it */
    [[nodiscard]] FQuat GetRotation() const;

    /** The direction the camera looks */
    [[nodiscard]] FVector GetForward() const;

    /** The direction of the picture's right */
    [[nodiscard]] FVector GetRight() const;

    /** The direction of the picture's top */
    [[nodiscard]] FVector GetUp() const;

    /** The perspective view's vertical field of view, in degrees */
    [[nodiscard]] static float GetFieldOfView();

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

    /** How fast the perspective view flies, in centimeters per second */
    float FlySpeed = 1000.0f;

    /** In the perspective view, the focal length in pixels for each pixel of the picture's height */
    static constexpr float FocalPerHeight = 0.9f;

    /** The nearest and farthest the target may be from the eye in perspective, in centimeters */
    static constexpr float MinimumDistance = 50.0f;
    static constexpr float MaximumDistance = 2000000.0f;
};
