#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "World/MEntity.h"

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

// What a drag in the viewport does to the selection
enum class EViewportTool : uint8
{
    Select,
    Move,
    Rotate,
    Scale,
};

// How the viewport draws the scene
enum class EViewMode : uint8
{
    Lit,        // final colors
    Unlit,      // base colors
    Wireframe,  // edges only
    Lighting,   // light without color
    Complexity, // cost per pixel
};

// A part of the gizmo
enum class EGizmoPart : uint8
{
    None,
    AxisX,
    AxisY,
    AxisZ,
    Ring,
    Center,
};

// What the mouse does over the picture in a frame, in UI pixels of the picture
struct FViewportInput final
{
    FVector2 Mouse{};
    FVector2 Delta{};
    float Wheel = 0.0f;
    bool bClicked = false;
    bool bRightClicked = false;
    bool bDraggingLeft = false;
    bool bDraggingRight = false;
    bool bDraggingMiddle = false;
    bool bCtrl = false;
};

// A sprite to draw: its corners on the picture, and how far it is
struct FSpriteQuad final
{
    MEntity Entity{};
    const class MTexture* Texture = nullptr;

    /** The corners on the picture, in the order of the texture's corners: top-left, top-right, bottom-right, bottom-left */
    FVector2 Corners[4]{};
    FColor Tint = FColor::White();

    /** The texture's coordinates at the top-left and the bottom-right corner, from 0 to 1: a sprite's region */
    FVector2 TexelMin{0.0f, 0.0f};
    FVector2 TexelMax{1.0f, 1.0f};

    /** How far from the camera, for sorting, the draw order, and true when a corner is behind the camera */
    float Depth = 0.0f;
    int32 DrawOrder = 0;
    bool bBehind = false;
};

// A line of the grid on the picture, in its pixels
struct FGridLine final
{
    FVector2 From{};
    FVector2 To{};
    FColor Color{};
};

// A line over the picture, in UI pixels
struct FOverlayLine final
{
    FVector2 From{};
    FVector2 To{};
    FColor Color{};
    float Width = 1.0f;
    bool bDashed = false;
};

// A text over the picture
struct FOverlayText final
{
    FVector2 Position{};
    FString Text{};
    FColor Color{};
};

// An entity's marker: a camera's shape, or a circle, larger when selected
struct FOverlayMarker final
{
    FVector2 Position{};
    bool bCamera = false;
    bool bSelected = false;
    FColor Color{};
};

// One handle of the gizmo
struct FGizmoHandle final
{
    FVector2 End{};
    FVector2 Direction{};
    FColor Color{};
};

// The gizmo of the tool on the selection
struct FGizmoView final
{
    bool bVisible = false;
    EViewportTool Tool = EViewportTool::Move;
    FVector2 Center{};
    float RingRadius = 0.0f;
    FColor RingColor{};
    float RingWidth = 2.5f;
    TArray<FGizmoHandle> Handles{};
    bool bCenterBox = false;
    bool bCenterActive = false;
};

// Everything drawn over the picture while editing
struct FViewportOverlayView final
{
    TArray<FOverlayLine> Lines{};
    TArray<FOverlayText> Texts{};
    TArray<FOverlayMarker> Markers{};
    FGizmoView Gizmo{};
    bool bComplexityLegend = false;
};

// What the picture shows while the game plays
struct FPlayOverlayView final
{
    FString Banner{};
    TArray<FString> Stats{};
};

// A ball of the navigation gizmo: its axis as the view sees it, its color and label, and the view it picks
struct FNavigationBall final
{
    FVector2 Offset{};
    int32 Color = 0;
    bool bPositive = true;
    FString Label{};
    EEditorView View = EEditorView::Top;
};

// The tab over the picture: the open scene and the kind of its view
struct FDocumentTabView final
{
    /** The document's name, such as "Moon" or "Ship" */
    FString Name{};

    /** How the view sees it, such as "top-down · ortho", or "prefab · isolated" */
    FString Kind{};

    /** True for the document the panels show */
    bool bActive = false;

    /** True when it has changes that are not saved */
    bool bUnsaved = false;

    /** True when it can close: a prefab's tab */
    bool bCanClose = false;

    /** What the tab is, for its tooltip */
    FString Tooltip{};
};

// The strip under the tabs while a prefab's tab is active: which prefab, and what the view shows of it
struct FPrefabStripView final
{
    /** The prefab, such as "Prefabs/Ship"; empty while a scene's tab is active */
    FString Path{};

    /** Its asset id */
    FString Id{};

    /** True while the colliders show */
    bool bCollision = false;

    /** True while the prefab's origin shows */
    bool bPivot = false;
};

// The strip above the viewport: a tab for each open document, and + to open another scene
struct FSceneStripView final
{
    /** The active prefab's strip */
    FPrefabStripView Prefab{};

    /** The tabs, the scene first */
    TArray<FDocumentTabView> Tabs{};

    /** True when + can open another scene */
    bool bCanOpenOther = false;

    /** The name of the camera entity the view pilots; empty when it pilots none */
    FString Piloted{};
};

// A tool's button
struct FViewportToolView final
{
    EViewportTool Tool = EViewportTool::Move;
    EUIIcon Icon = EUIIcon::Move;
    bool bChosen = false;
    FString Tooltip{};
};

// How many panes the viewport shows
enum class EViewportLayout : uint8
{
    One,  // One view
    Two,  // Two views side by side
    Four, // Four views in a grid
};

// The viewport's own menu actions
enum class EViewportAction : uint8
{
    SetLayout,    // Value: 1, 2 or 4
    ToggleShow,   // Value: Grid, Sprites, Icons, CameraFrames or Bounds
    ToggleDebug,  // Value: the debug category
    SetView,      // Value: the view's number
    TypeGroupFolder,
    GroupIntoFolder,
};

