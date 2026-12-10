#pragma once

#include "CoreMinimal.h"
#include "Rendering/FCameraView.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// The camera of the editor's viewport: one of the six orthographic views along the world's
// axes, or a perspective view that looks at a target from a distance, which orbits, turns
// around its own eye and flies. Top looks down the world's Z axis with world +X up and +Y to
// the right, as the 2D plane of a top-down scene; Front looks along +X, with +Y to the right
// and +Z up. Every move keeps the pose inside its limits; Frame can also move there smoothly,
// over the next calls to Advance
//
//     View.Frame(Min, Max, PictureSize, true);
//     View.Advance(FrameSeconds);
//     const FCameraPoint Point = View.Project(Location, PictureSize);
class MEditorViewCamera final
{
public: // Functions
    /** Where the view looks from now */
    [[nodiscard]] const FEditorViewPose& GetPose() const { return Pose; }

    /** Where the view ends up: the end of a smooth move while one runs, the pose otherwise */
    [[nodiscard]] const FEditorViewPose& GetFinalPose() const { return Goal.IsSet() ? Goal.GetValue() : Pose; }

    /** True while a smooth move runs */
    [[nodiscard]] bool IsMoving() const { return Goal.IsSet(); }

    /** The perspective view's vertical field of view, in degrees */
    [[nodiscard]] float GetFieldOfView() const { return FieldOfView; }

    /** The view it gives: orthographic along its axis, or perspective from its orbit */
    [[nodiscard]] FCameraView GetCameraView() const;

    /**
     * The world point at the picture point Screen: on the plane through Target that faces the camera, or on the ground
     * for the perspective view
     */
    [[nodiscard]] FVector Unproject(FVector2 Screen, FVector2 PictureSize) const;

    /**
     * The world point at the picture point Screen on the ground, the plane Z = 0, in the perspective view; Unproject's
     * point in the orthographic views or when the line of sight misses the ground
     */
    [[nodiscard]] FVector UnprojectToGround(FVector2 Screen, FVector2 PictureSize) const;

    /** Where the world point Location shows in a picture of PictureSize pixels */
    [[nodiscard]] FCameraPoint Project(const FVector& Location, FVector2 PictureSize) const;

    /** The name of the view, such as "Top" */
    [[nodiscard]] static FStringView GetName(EEditorView View);

    /** The view's key, such as "7" for Top */
    [[nodiscard]] static FStringView GetShortcut(EEditorView View);

    /** Moves the view by Delta pixels of a picture PictureSize pixels large, as a drag does: the point at the target follows the mouse */
    void Pan(FVector2 Delta, FVector2 PictureSize);

    /**
     * Zooms by Steps of the wheel, keeping the world point under ScreenPoint where it is in the orthographic views; in
     * perspective the eye moves toward the target, and on through it
     */
    void Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize);

    /**
     * Turns the perspective view around the world point Pivot by Delta pixels of a drag: Pivot keeps its place on the
     * picture and its distance from the eye, and the view's target moves to the pivot's depth along its center line
     */
    void Orbit(FVector2 Delta, const FVector& Pivot);

    /** Turns the perspective view around its own eye by Delta pixels of a drag, as mouse look does */
    void Look(FVector2 Delta);

    /**
     * Moves the perspective view's eye and target by Offset centimeters: Offset.X along the view, Offset.Y to its right
     * and Offset.Z up the world's Z axis
     */
    void Fly(const FVector& Offset);

    /**
     * Looks at the box from Min to Max from the same direction, near enough that all of it fills most of a picture
     * PictureSize pixels large. With bSmooth, the view moves there over the next calls to Advance
     */
    void Frame(const FVector& Min, const FVector& Max, FVector2 PictureSize, bool bSmooth);

    /** Looks in perspective from Eye along Forward, as a camera placed there sees */
    void LookFrom(const FVector& Eye, const FVector& Forward);

    /**
     * Looks from NewView. Between perspective and orthographic, things at the target keep their size in a picture
     * PictureSize pixels large; perspective comes back at its last angle
     */
    void SwitchView(EEditorView NewView, FVector2 PictureSize);

    /** Looks in perspective the way the flat view looks now, things at the target keeping their size, so an orbit starts there */
    void TurnToPerspective(FVector2 PictureSize);

    /** Looks at the scene's 2D plane from PlaneView, as SwitchView does, marked so an orbit never turns it */
    void ShowPlane(EEditorView PlaneView, FVector2 PictureSize);

    /** Looks from NewPose at once, kept inside the view's limits */
    void MoveTo(const FEditorViewPose& NewPose);

    /** Sets the perspective view's vertical field of view, in degrees, as a camera's lens */
    void SetFieldOfView(float Degrees);

    /** Moves a smooth move on by Seconds; it ends exactly at its goal */
    void Advance(float Seconds);

private:
    /** Unclamped kept inside the limits: the pitch, the distance and the orthographic zoom */
    [[nodiscard]] static FEditorViewPose Clamp(const FEditorViewPose& Unclamped);

    /**
     * The pose Alpha of the way from From to To, two poses of the same view: the distance and the zoom by ratio, the
     * yaw the short way round
     */
    [[nodiscard]] static FEditorViewPose Blend(const FEditorViewPose& From, const FEditorViewPose& To, float Alpha);

    /** The focal length of the perspective view, in pixels for each pixel of the picture's height */
    [[nodiscard]] float GetFocalPerHeight() const;

public: // Variables
    /** Every view, in menu order */
    static constexpr EEditorView Views[] = {EEditorView::Perspective, EEditorView::Top, EEditorView::Bottom,
        EEditorView::Front, EEditorView::Back, EEditorView::Right, EEditorView::Left};

    /** The vertical field of view a view starts with, in degrees: a focal length of 0.9 picture heights */
    static constexpr float DefaultFieldOfView = 58.109208f;

private: // Variables
    /** Where the view looks from now */
    FEditorViewPose Pose{};

    /** The perspective view's vertical field of view, in degrees */
    float FieldOfView = DefaultFieldOfView;

    /** Where a smooth move ends; unset when none runs */
    TOptional<FEditorViewPose> Goal{};
};
