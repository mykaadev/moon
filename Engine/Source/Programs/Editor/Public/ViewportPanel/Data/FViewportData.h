#pragma once

#include "CoreMinimal.h"
#include "Math/FTransform.h"
#include "Rendering/FCamera2D.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"
#include "ViewportPanel/Data/MEditorViewCamera.h"
#include "World/MWorld.h"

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
struct FSceneStripView final
{
    FString Name{};
    FString Kind{};
    bool bCanOpenOther = false;
    FString Tooltip{};
};

// A tool's button
struct FViewportToolView final
{
    EViewportTool Tool = EViewportTool::Move;
    EUIIcon Icon = EUIIcon::Move;
    bool bChosen = false;
    FString Tooltip{};
};

// The viewport's own menu actions
enum class EViewportAction : uint8
{
    ToggleShow,   // Value: Grid, Sprites, Icons, CameraFrames or Bounds
    ToggleDebug,  // Value: the debug category
    SetView,      // Value: the view's number
    TypeGroupFolder,
    GroupIntoFolder,
};

// The viewport's state: the one source of truth for the tool, which only its library reads and writes
struct FViewportData final
{
    /** The editor's camera, and the game's camera of the last picture while playing */
    MEditorViewCamera View{};
    FCamera2D PlayCamera{};

    /** The picture's size in pixels, and the pixels per UI pixel, from the last time the panel was drawn */
    FVector2 PictureSize{};
    float Density = 1.0f;

    /** The tool, the view mode, and the snaps */
    EViewportTool Tool = EViewportTool::Move;
    EViewMode Mode = EViewMode::Lit;
    bool bSnapLocation = true;
    bool bSnapRotation = true;
    bool bSnapScale = false;

    /** The shown things, and the setting that keeps them */
    bool bShowGrid = true;
    bool bShowSprites = true;
    bool bShowIcons = true;
    bool bShowCameraFrames = true;
    bool bShowBounds = true;
    TSetting<FString> ShowSetting{};

    /** The world point that was right-clicked, where Place Here puts entities, and the folder typed in Group into Folder */
    FVector ContextPoint{};
    FString GroupFolder{};

    /** The scene document's open count when the view last followed a scene's plane */
    uint64 SeenOpenCount = UINT64_MAX;

    /** The gizmo part being dragged, the entity, where the drag started, and the transforms then */
    EGizmoPart Dragging = EGizmoPart::None;
    MEntity DragEntity{};
    FVector2 DragStart{};
    FTransform DragStartWorld{};
    FTransform DragStartLocal{};

    /** The other selected entities that a move carries along, with their world transforms when the drag began */
    TArray<MEntity> DragOthers{};
    TArray<FTransform> DragOthersStart{};

    /** True when the drag's transaction is open */
    bool bDragTransaction = false;

    /** The number of sprites drawn in the last picture */
    int32 DrawnSprites = 0;
};
