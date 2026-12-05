#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Math/FTransform.h"
#include "Rendering/FCameraView.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"
#include "ViewportPanel/Data/FPickMesh.h"
#include "ViewportPanel/Data/FViewportPane.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "World/MWorld.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// The viewport's state: the one source of truth for the tool, which only its library reads and writes
struct FViewportData final
{
    /** True once the game's camera has shown in this play, so ejecting can start from it */
    bool bPlayCameraShown = false;

    /** The pixel of the game's picture under the mouse, for the brightness probe; unset when the mouse is elsewhere */
    TOptional<FVector2> ProbePixel;

    /** True while the view was ejected from the game's camera last frame, to notice the change */
    bool bWasEjected = false;

    /** How many panes the panel shows */
    EViewportLayout Layout = EViewportLayout::One;

    /** Each pane's camera and picture size. View and PictureSize below are the current pane's, which outside drawing is the active pane */
    TArray<FViewportPane> Panes{};

    /** The pane the mouse last pressed in, which the commands and keys act on */
    int32 ActivePane = 0;

    /** The pane whose camera View and PictureSize hold now */
    int32 CurrentPane = 0;

    /** The saved view bookmarks of every scene, as the setting editor.ViewBookmarks holds them */
    TSetting<FString> BookmarkSetting{};

    /** The camera entity the view looks through and moves, while piloting; none otherwise */
    FEntityId Piloted{};

    /** The pane whose view pilots the camera */
    int32 PilotPane = 0;

    /** How many frames in a row the view has stood still while piloting, since the mouse last moved it */
    int32 PilotStillFrames = 0;

    /** The view's pose when the piloted camera was last written, to notice a move */
    FEditorViewPose PilotPose{};

    /** A look that waits for the picture to have a size, or for the meshes it fits to load: the first look's fit, a focus on the selection, or the zoom of a piloted flat camera. The latest one wins */
    TFunction<void()> WaitingLook{};

    /** The prefab tab that waits for "close without saving" to be confirmed; -1 for none */
    int32 PendingClose = -1;

    /** The editor's camera, and the game's camera of the last picture while playing */
    MEditorViewCamera View{};
    FCameraView PlayCamera{};

    /** The picture's size in pixels, and the pixels per UI pixel, from the last time the panel was drawn */
    FVector2 PictureSize{};
    float Density = 1.0f;

    /** The tool, the view mode, the gizmo's axes, and the snaps */
    EViewportTool Tool = EViewportTool::Move;
    EViewMode Mode = EViewMode::Lit;
    EGizmoSpace Space = EGizmoSpace::World;
    bool bSnapLocation = true;
    bool bSnapRotation = true;
    bool bSnapScale = false;

    /** The shown things, and the setting that keeps them */
    bool bShowGrid = true;
    bool bShowSprites = true;
    bool bShowIcons = true;
    bool bShowCameraFrames = true;
    bool bShowBounds = true;

    /** True while a prefab's origin, where an instance's place is, shows in its tab */
    bool bShowPivot = true;
    TSetting<FString> ShowSetting{};

    /** The world point that was right-clicked, where Place Here puts entities, and the folder typed in Group into Folder */
    FVector ContextPoint{};
    FString GroupFolder{};

    /** The editor's document serial when the open document last got its first look, or had its views restored */
    uint64 SeenOpenCount = UINT64_MAX;

    /** The gizmo's drag, while one runs */
    FGizmoDrag Drag{};

    /** The gizmo part under the mouse, lit to show that a press takes it */
    EGizmoPart Hovered = EGizmoPart::None;

    /** True while the right button flies the perspective view */
    bool bFlying = false;

    /** True once the right button's hold moved the view, so letting go opens no menu */
    bool bFlew = false;

    /** True while Alt and the left button orbit the perspective view */
    bool bOrbiting = false;

    /** The world point under the mouse when the orbit began, which the view turns around */
    FVector OrbitPivot{};

    /** How fast the perspective view flies, in centimeters per second */
    float FlySpeed = 1000.0f;

    /** True once the wheel changed the fly speed and the user's settings do not have it yet */
    bool bFlySpeedChanged = false;

    /** The triangles of each mesh asset that picking or the wireframe needed, by asset */
    TMap<FAssetId, FPickMesh> PickMeshes{};

    /** The number of sprites drawn in the last picture */
    int32 DrawnSprites = 0;

    /** A world with only what the asset dragged over the view would place, drawn under the mouse */
    TUniquePtr<MWorld> DropPreview;

    /** The asset in DropPreview */
    FAssetId DropPreviewAsset{};

    /** The root of DropPreview, moved under the mouse */
    MEntity DropPreviewRoot{};

    /** The pane the drag is over; IndexNone when none */
    int32 DropPreviewPane = IndexNone;

    /** Where the mouse was, in pixels of the picture, when the drop preview last found its place; unset before the first time */
    TOptional<FVector2> LastPreviewPixel;

    /** The view's pose when the drop preview last found its place */
    FEditorViewPose LastPreviewPose{};

    /** The point under the mouse that the drop preview last found, before resting the asset on it */
    FVector PreviewPoint{};
};
