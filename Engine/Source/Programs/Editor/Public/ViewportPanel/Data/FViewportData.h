#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Math/FTransform.h"
#include "Rendering/FCameraView.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"
#include "ViewportPanel/Data/FViewportPane.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "ViewportPanel/ViewportPanelTypes.h"
#include "World/MWorld.h"

// The viewport's state: the one source of truth for the tool, which only its library reads and writes
struct FViewportData final
{
    /** The current pane: its camera and its picture size */
    [[nodiscard]] FViewportPane& GetPane() { return Panes[CurrentPane]; }

    /** The current pane: its camera and its picture size */
    [[nodiscard]] const FViewportPane& GetPane() const { return Panes[CurrentPane]; }

    /** True once the game's camera has shown in this play, so ejecting can start from it */
    bool bPlayCameraShown = false;

    /** The pixel of the game's picture under the mouse, for the brightness probe; unset when the mouse is elsewhere */
    TOptional<FVector2> ProbePixel;

    /** True while the view was ejected from the game's camera last frame, to notice the change */
    bool bWasEjected = false;

    /** How many panes the panel shows */
    EViewportLayout Layout = EViewportLayout::One;

    /** Each pane's camera and picture size; there is always one */
    TArray<FViewportPane> Panes = {FViewportPane()};

    /** The pane the mouse last pressed in, which the commands and keys act on */
    int32 ActivePane = 0;

    /** The pane being drawn or acted on now: while drawing, each in turn; otherwise the active pane */
    int32 CurrentPane = 0;

    /** The saved view bookmarks of every scene */
    FViewBookmarkList Bookmarks;

    /** True when the bookmarks are kept in the user's file: not in automated runs, nor when the file cannot be read */
    bool bKeepBookmarks = false;

    /** The camera entity the view looks through and moves, while piloting; none otherwise */
    FEntityId Piloted;

    /** The pane whose view pilots the camera */
    int32 PilotPane = 0;

    /** How many frames in a row the view has stood still while piloting, since the mouse last moved it */
    int32 PilotStillFrames = 0;

    /** The view's pose when the piloted camera was last written, to notice a move */
    FEditorViewPose PilotPose;

    /**
     * A look that waits for the picture to have a size, or for the meshes it fits to load: the first look's fit, a
     * focus on the selection, or the zoom of a piloted flat camera. The latest one wins
     */
    TFunction<void()> WaitingLook{};

    /** How the played game's last picture was seen, in the pane's points; unset without a camera */
    TOptional<FCameraView> PlayView;

    /** The pixels per UI pixel, from the last time the panel was drawn */
    float Density = 1.0f;

    /** The tool, and the gizmo's axes */
    EViewportTool Tool = EViewportTool::Move;
    EGizmoSpace Space = EGizmoSpace::World;

    /** Which snaps are on, by EViewportSnap */
    bool bSnaps[static_cast<int32>(EViewportSnap::Count)] = {true, true, false};

    /** The settings that keep the size of each snap's steps, by EViewportSnap */
    TSetting<float> SnapSizes[static_cast<int32>(EViewportSnap::Count)];

    /** How far the strip of document tabs is scrolled, in pixels */
    float TabScroll = 0.0f;

    /** What the strip last came to rest on: the tab in front, and the room the tabs had */
    FViewportTabRest TabRest;

    /** The shown things, and the setting that keeps them */
    bool bShowGrid = true;
    bool bShowSprites = true;
    bool bShowIcons = true;
    bool bShowCameraFrames = true;
    bool bShowBounds = false;

    /** True while a prefab's origin, where an instance's place is, shows in its tab */
    bool bShowPivot = true;

    /** The setting that keeps the shown things between runs */
    TSetting<FString> ShowSetting;

    /** The setting's text the shown things were last read from, so only a new text changes them */
    TOptional<FString> ShownRead;

    /** The world point that was right-clicked, where Place Here puts entities */
    FVector ContextPoint;

    /** True when the right click hit an entity, so the menu is the selection's; false for empty ground */
    bool bContextOnEntity = false;

    /** The editor's document serial when the open document last got its first look, or had its views restored */
    uint64 SeenOpenCount = UINT64_MAX;

    /** The gizmo's drag, while one runs */
    FGizmoDrag Drag;

    /** The gizmo part under the mouse, lit to show that a press takes it */
    EGizmoPart Hovered = EGizmoPart::None;

    /** True while the right button flies the perspective view */
    bool bFlying = false;

    /** True once the right button's hold moved the view, so letting go opens no menu */
    bool bFlew = false;

    /** True while Alt and the left button, or a drag on the navigation disc, orbit the perspective view */
    bool bOrbiting = false;

    /** The world point under the mouse when the orbit began, which the view turns around */
    FVector OrbitPivot;

    /** True while the left button, pressed on the navigation disc, is held */
    bool bDiscHeld = false;

    /** The view of the disc's ball the press began on; unset when it began on the disc's face */
    TOptional<EEditorView> DiscBall;

    /** How far the mouse moved since the left press on the disc, or with Alt in a flat view, in pixels */
    float PressTravel = 0.0f;

    /** How fast the perspective view flies, in centimeters per second */
    float FlySpeed = 1000.0f;

    /** True once the wheel changed the fly speed and the user's settings do not have it yet */
    bool bFlySpeedChanged = false;

    /** The number of sprites drawn in the last picture */
    int32 DrawnSprites = 0;

    /** A world with only what the asset dragged over the view would place, drawn under the mouse */
    TUniquePtr<MWorld> DropPreview;

    /** The asset in DropPreview */
    FAssetId DropPreviewAsset;

    /** The root of DropPreview, moved under the mouse */
    MEntity DropPreviewRoot;

    /** The pane the drag is over; IndexNone when none */
    int32 DropPreviewPane = IndexNone;

    /** Where the mouse was, in pixels of the picture, when the drop preview last found its place; unset before the first time */
    TOptional<FVector2> LastPreviewPixel;

    /** The view's pose when the drop preview last found its place */
    FEditorViewPose LastPreviewPose;

    /** The point under the mouse that the drop preview last found, before resting the asset on it */
    FVector PreviewPoint;
};
