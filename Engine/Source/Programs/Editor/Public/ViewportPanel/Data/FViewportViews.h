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

// Where the editor's view looks from: its direction, the point it looks at, and how near it is
struct FEditorViewPose final
{
    /** The direction it looks from */
    MPROPERTY()
    EEditorView View = EEditorView::Top;

    /** The point the view centers on, in centimeters */
    MPROPERTY()
    FVector Target{};

    /** In the orthographic views, the pixels of the picture per centimeter */
    MPROPERTY()
    float PixelsPerCentimeter = 0.1f;

    /** In perspective, the turn around the world's Z axis, in degrees */
    MPROPERTY()
    float Yaw = -35.0f;

    /** In perspective, how far it looks down, in degrees */
    MPROPERTY()
    float Pitch = 30.0f;

    /** In perspective, how far the eye is from Target, in centimeters */
    MPROPERTY()
    float Distance = 3000.0f;

    /** True while it looks at the scene's 2D plane: an orthographic view that an orbit never turns */
    MPROPERTY()
    bool bPlane = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FEditorViewPose& Other) const = default;

    /** True for the six views along the axes */
    [[nodiscard]] bool IsOrthographic() const { return View != EEditorView::Perspective; }

    /** The direction it looks */
    [[nodiscard]] FVector GetForward() const;

    /** The direction of the picture's right, level with the ground in perspective so the view never rolls */
    [[nodiscard]] FVector GetRight() const;

    /** The direction of the picture's top */
    [[nodiscard]] FVector GetUp() const;

    /** Where the eye is: Distance behind Target in perspective, Target itself in the orthographic views */
    [[nodiscard]] FVector GetEye() const;

    /** The turn whose forward, right and up axes are the view's, as a 3D scene is seen through it */
    [[nodiscard]] FQuat GetRotation() const;
};

// How many panes the viewport shows
enum class EViewportLayout : uint8
{
    One,  // One view
    Two,  // Two views side by side
    Four, // Four views in a grid
};

// The viewport's panes as a restart keeps them
struct FViewportViews final
{
    /** How many panes it shows */
    MPROPERTY()
    EViewportLayout Layout = EViewportLayout::One;

    /** The pane the commands and keys act on */
    MPROPERTY()
    int32 ActivePane = 0;

    /** Each pane's view, in order */
    MPROPERTY()
    TArray<FEditorViewPose> Poses{};
};
