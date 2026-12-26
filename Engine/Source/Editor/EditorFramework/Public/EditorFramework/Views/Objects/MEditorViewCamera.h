#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Views/Types/FEditorViewPose.h"
#include "Rendering/Types/FCameraView.h"

// The camera of a view in the editor: six orthographic views or a perspective view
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

    /** The world point at the picture point Screen, on the target plane or the ground */
    [[nodiscard]] FVector Unproject(FVector2 Screen, FVector2 PictureSize) const;

    /** The world point at the picture point Screen on the ground plane Z = 0, in perspective */
    [[nodiscard]] FVector UnprojectToGround(FVector2 Screen, FVector2 PictureSize) const;

    /** Where the world point Location shows in a picture of PictureSize pixels */
    [[nodiscard]] FCameraPoint Project(const FVector& Location, FVector2 PictureSize) const;

    /** The name of the view, such as "Top" */
    [[nodiscard]] static FStringView GetName(EEditorView View);

    /** The view's key, such as "7" for Top */
    [[nodiscard]] static FStringView GetShortcut(EEditorView View);

    /** Moves the view by Delta pixels of a picture PictureSize pixels large, as a drag does */
    void Pan(FVector2 Delta, FVector2 PictureSize);

    /** Zooms by Steps of the wheel, keeping the point under ScreenPoint fixed */
    void Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize);

    /** Turns the perspective view around the world point Pivot by Delta pixels of a drag */
    void Orbit(FVector2 Delta, const FVector& Pivot);

    /** Turns the perspective view around its own eye by Delta pixels of a drag, as mouse look does */
    void Look(FVector2 Delta);

    /** Moves the perspective view's eye and target by Offset centimeters */
    void Fly(const FVector& Offset);

    /** Looks at the box from Min to Max so it fills most of the picture */
    void Frame(const FVector& Min, const FVector& Max, FVector2 PictureSize, bool bSmooth);

    /** Looks in perspective from Eye along Forward, as a camera placed there sees */
    void LookFrom(const FVector& Eye, const FVector& Forward);

    /** Looks from NewView, keeping the target's size across perspective and orthographic switches */
    void SwitchView(EEditorView NewView, FVector2 PictureSize);

    /** Looks in perspective the way the flat view looks now, so an orbit starts there */
    void TurnToPerspective(FVector2 PictureSize);

    /** Looks at the scene's 2D plane from PlaneView, marked so an orbit never turns it */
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

    /** The pose Alpha of the way from From to To, two poses of the same view */
    [[nodiscard]] static FEditorViewPose Blend(const FEditorViewPose& From, const FEditorViewPose& To, float Alpha);

    /** The focal length of the perspective view, in pixels for each pixel of the picture's height */
    [[nodiscard]] float GetFocalPerHeight() const;

public: // Variables
    /** Every view, in menu order */
    static constexpr EEditorView Views[] = {EEditorView::Perspective, EEditorView::Top, EEditorView::Bottom,
        EEditorView::Front, EEditorView::Back, EEditorView::Right, EEditorView::Left};

    /** The vertical field of view a view starts with, in degrees */
    static constexpr float DefaultFieldOfView = 58.109208f;

private: // Variables
    /** Where the view looks from now */
    FEditorViewPose Pose;

    /** The perspective view's vertical field of view, in degrees */
    float FieldOfView = DefaultFieldOfView;

    /** Where a smooth move ends; unset when none runs */
    TOptional<FEditorViewPose> Goal;
};
