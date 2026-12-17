#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Rendering/RenderingTypes.h"
#include "UI/UITypes.h"
#include "ViewportPanel/Data/FViewBookmarkList.h"
#include "ViewportPanel/Data/FViewportViews.h"
#include "World/MEntity.h"

// What a drag in the viewport does to the selection
enum class EViewportTool : uint8
{
    Select,
    Move,
    Rotate,
    Scale,
};

// A part of the gizmo
enum class EGizmoPart : uint8
{
    None,
    AxisX,   // the arrow or box along X
    AxisY,   // the arrow or box along Y
    AxisZ,   // the arrow or box along Z
    PlaneYZ, // the square across X, between Y and Z
    PlaneXZ, // the square across Y, between X and Z
    PlaneXY, // the square across Z, between X and Y
    RingX,   // the ring that turns around X
    RingY,   // the ring that turns around Y
    RingZ,   // the ring that turns around Z
    Center,  // the middle: moves along the view's plane, or scales evenly
};

// Which axes the gizmo moves and turns along
enum class EGizmoSpace : uint8
{
    World, // the world's X, Y and Z
    Local, // the selected entity's own axes
};

// What the gizmo snaps to steps
enum class EViewportSnap : uint8
{
    Location,
    Rotation,
    Scale,

    Count, // The number of snaps; not a snap
};

// A snap's button on the bar
struct FViewportSnapView final
{
    /** The id of its menu of sizes */
    FString Id;

    /** Its size, such as "16" */
    FString Label;

    /** What it does */
    FString Tooltip;

    /** Its icon */
    EUIIcon Icon = EUIIcon::Grid;

    /** True while it is on */
    bool bOn = false;
};

// What the mouse does over the picture in a frame, in UI pixels of the picture
struct FViewportInput final
{
    /** Where the mouse is */
    FVector2 Mouse;

    /** How far the mouse moved this frame */
    FVector2 Delta;

    /** The wheel's turn this frame */
    float Wheel = 0.0f;

    /** True when the left button clicked */
    bool bClicked = false;

    /** True when the right button clicked */
    bool bRightClicked = false;

    /** True while the left button drags */
    bool bDraggingLeft = false;

    /** True while the right button drags */
    bool bDraggingRight = false;

    /** True while the middle button drags */
    bool bDraggingMiddle = false;

    /** True while Ctrl is held */
    bool bCtrl = false;

    /** True while Alt is held: a left drag orbits */
    bool bAlt = false;
};

// Where the gizmo is and which way its handles point, in the world
struct FGizmoFrame final
{
    /** Its middle: the selected entity's place */
    FVector Origin;

    /** The directions of its X, Y and Z handles, each of length 1 */
    FVector Axes[3] = {FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, 1.0f)};

    /** How long a handle is in the world, in centimeters, so it keeps one size on the screen */
    float Length = 100.0f;
};

// An entity a gizmo drag changes, with its world transform when the drag began
struct FDraggedEntity final
{
    /** The entity */
    MEntity Entity;

    /** Its world transform when the drag began */
    FTransform StartWorld;

    /** Its local scale when the drag began */
    FVector StartScale = FVector::One();
};

// A drag of the gizmo: the part held, the entities under it, and how things were when it began
struct FGizmoDrag final
{
    /** The part being dragged; None while no drag runs */
    EGizmoPart Part = EGizmoPart::None;

    /** The entities the drag changes, the one the gizmo sits on first, then the other selected ones */
    TArray<FDraggedEntity> Entities;

    /** Where the press was, in pixels of the picture */
    FVector2 Start;

    /** Where the gizmo was and which way it pointed when the drag began */
    FGizmoFrame Frame;

    /** True once the drag's undo step is open */
    bool bTransaction = false;

    /** True once the drag changed something */
    bool bMoved = false;

    /** How far a ring has turned since the drag began, in degrees, counting past whole turns */
    float Degrees = 0.0f;
};

// A line of sight into the world: where it starts, and its direction, of length 1
//
//     const FViewRay Down = FViewRay(Above, FVector(0.0f, 0.0f, -1.0f));
struct FViewRay final
{
    /** A line from the world's origin along its forward axis */
    FViewRay() = default;

    /** A line from InStart toward InDirection */
    FViewRay(const FVector& InStart, const FVector& InDirection)
        : Start(InStart)
        , Direction(InDirection)
    {
    }

    /** Where the line starts */
    FVector Start;

    /** Its direction, of length 1 */
    FVector Direction = FVector(1.0f, 0.0f, 0.0f);
};

// A mesh entity that a line of sight hit
struct FMeshHit final
{
    /** The entity */
    MEntity Entity;

    /** How far along the line, in centimeters */
    float Distance = 0.0f;

    /** Where the line meets it, in the world */
    FVector Location;
};

// A sprite to draw: its corners on the picture, and how far it is
struct FSpriteQuad final
{
    /** The sprite's entity */
    MEntity Entity;

    /** The sprite's texture */
    const class MTexture* Texture = nullptr;

    /** The corners on the picture: top-left, top-right, bottom-right, bottom-left */
    TStaticArray<FVector2, 4> Corners;

    /** The color the texture is multiplied by */
    FColor Tint = FColor::White();

    /** The texture's coordinates at the top-left corner, from 0 to 1 */
    FVector2 TexelMin = FVector2(0.0f, 0.0f);

    /** The texture's coordinates at the bottom-right corner, from 0 to 1 */
    FVector2 TexelMax = FVector2(1.0f, 1.0f);

    /** How far from the camera, for sorting */
    float Depth = 0.0f;

    /** The sprite's draw order */
    int32 DrawOrder = 0;

    /** True when a corner is behind the camera */
    bool bBehind = false;
};

// A text over the picture
struct FOverlayText final
{
    /** Where it starts on the picture */
    FVector2 Position;

    /** The words */
    FString Text;

    /** Their color */
    FColor Color;
};

// What a badge shows
enum class EBadgePicture : uint8
{
    Camera, // a camera
    Sun,    // a directional light
    Sky,    // a sky light
    Point,  // a point light
    Spot,   // a spot light
    Ring,   // a thick white ring alone, drawn in the accent over a selected badge
    Count,  // how many pictures there are
};

// An entity's marker in the scene, a fixed size in pixels at any distance. In perspective the
// scene's surfaces hide it, unless it is on top; in the flat views it is always seen
struct FOverlayMarker final
{
    /** Where it is in the world */
    FVector Location;

    /** The picture of its round badge, for cameras and lights; unset for a small square dot, for an entity that shows nothing else */
    TOptional<EBadgePicture> Badge;

    /** True when its entity is selected, which draws a dot larger and a badge with an accent ring */
    bool bSelected = false;

    /** True when the scene never hides it */
    bool bOnTop = false;

    /** True when it shows faintly through what hides it in perspective, as the main selection's does */
    bool bSeeThrough = false;

    /** A dot's color, or what a badge's picture is multiplied by */
    FColor Color;
};

// A shape of the gizmo on the picture, in UI pixels
struct FGizmoShape final
{
    /** The part it belongs to, which the mouse takes */
    EGizmoPart Part = EGizmoPart::None;

    /** The corners: a line through them, or the edge of a filled shape */
    TArray<FVector2> Points;

    /** Its color */
    FColor Color;

    /** The line's width in UI pixels */
    float Width = 2.5f;

    /** True to fill the shape that the corners make; it must be convex */
    bool bFilled = false;

    /** True when the line goes back to the first corner */
    bool bClosed = false;
};

// Everything drawn over the picture while editing: lines and markers in the scene, texts and the gizmo on the canvas
struct FViewportOverlayView final
{
    /** Lines in the scene: 3D lines, their width in pixels */
    TArray<FDebugShape> Lines;

    /** Words on the canvas */
    TArray<FOverlayText> Texts;

    /** Badges and dots in the scene */
    TArray<FOverlayMarker> Markers;

    /** The shapes of the tool's gizmo on the selection, drawn in order; empty when it does not show */
    TArray<FGizmoShape> GizmoShapes;
};

// What the picture shows while the game plays
struct FPlayOverlayView final
{
    /** The line across the top */
    FString Banner;

    /** Numbers shown under the banner, one line each */
    TArray<FString> Stats;
};

// A ball of the navigation disc: its axis as the view sees it, its color and label, and the view it picks
struct FNavigationBall final
{
    /** Its axis as the view sees it, from the gizmo's middle */
    FVector2 Offset;

    /** The axis's color: 0 for X, 1 for Y, 2 for Z */
    int32 Color = 0;

    /** True for the positive end of the axis */
    bool bPositive = true;

    /** The axis's letter */
    FString Label;

    /** The view a click picks: the ball's own, or the opposite side for the current view's ball */
    EEditorView View = EEditorView::Top;

    /** True for the ball of the view shown now, which is ringed */
    bool bCurrent = false;
};

// The tab over the picture: the open scene and the type of its view
struct FDocumentTabView final
{
    /** The document's name, such as "Moon" or "Ship" */
    FString Name;

    /** True for the document the panels show */
    bool bActive = false;

    /** True when it has changes that are not saved */
    bool bUnsaved = false;

    /** True when it can close: a prefab's tab */
    bool bCanClose = false;

    /** What the tab is, for its tooltip */
    FString Tooltip;
};

// What the strip of tabs last came to rest on; when it changes, the tab in front comes into view again
struct FViewportTabRest final
{
    [[nodiscard]] bool operator==(const FViewportTabRest& Other) const = default;

    /** The tab in front */
    int32 Active = -1;

    /** The room the tabs had, in pixels */
    float Room = 0.0f;
};

// The strip under the tabs while a prefab's tab is active: which prefab, and what the view shows of it
struct FPrefabStripView final
{
    /** True while a prefab's tab is active */
    bool bShown = false;

    /** True while the colliders show */
    bool bCollision = false;

    /** True while the prefab's origin shows */
    bool bPivot = false;

    /** True while a copy of the prefab runs */
    bool bSimulating = false;
};

// The strip above the viewport: a tab for each open document, and + to open another scene
struct FSceneStripView final
{
    /** The active prefab's strip */
    FPrefabStripView Prefab;

    /** The tabs, the scene first */
    TArray<FDocumentTabView> Tabs;

    /** True when + can open another scene */
    bool bCanOpenOther = false;

    /** The name of the camera entity the view pilots; empty when it pilots none */
    FString Piloted;

    /** The piloted entity's icon, as its Outliner row shows it */
    EUIIcon PilotedIcon = EUIIcon::Box;

    /** The piloted entity's icon color */
    FColor PilotedColor;
};

// A tool's button
struct FViewportToolView final
{
    /** The tool */
    EViewportTool Tool = EViewportTool::Move;

    /** Its icon */
    EUIIcon Icon = EUIIcon::Move;

    /** True for the tool in use */
    bool bChosen = false;

    /** What it does */
    FString Tooltip;
};

// The viewport's own menu actions
enum class EViewportAction : uint8
{
    ToggleShow,      // Value: Grid, Sprites, Icons, CameraFrames or Bounds
    ToggleDebug,     // Value: the debug category
};
