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

    /** The view's center and zoom when the piloted camera was last written, to notice a move */
    FVector PilotTarget{};
    float PilotPixels = 0.0f;

    /** True until the view's zoom fits the piloted camera's size, which needs the picture's size */
    bool bPilotFit = false;

    /** The prefab tab that waits for "close without saving" to be confirmed; -1 for none */
    int32 PendingClose = -1;

    /** The editor's camera, and the game's camera of the last picture while playing */
    MEditorViewCamera View{};
    FCameraView PlayCamera{};

    /** How the played game's last picture was seen, in the pane's points, perspective included; unset without a camera. PlayCamera is the flat view, in pixels */
    TOptional<FCameraView> PlayView{};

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

    /** The scene document's open count when the view last followed a scene's plane */
    uint64 SeenOpenCount = UINT64_MAX;

    /** The gizmo part being dragged, the entity, where the drag started, and the transforms then */
    EGizmoPart Dragging = EGizmoPart::None;
    MEntity DragEntity{};
    FVector2 DragStart{};
    FTransform DragStartWorld{};
    FTransform DragStartLocal{};

    /** Where the gizmo was and which way it pointed when the drag began */
    FGizmoFrame DragFrame{};

    /** The gizmo part under the mouse, lit to show that a press takes it */
    EGizmoPart Hovered = EGizmoPart::None;

    /** True while the right button flies the perspective view, and true once that hold moved it, so letting go opens no menu */
    bool bFlying = false;
    bool bFlew = false;

    /** True while Alt and the left button orbit the perspective view */
    bool bOrbiting = false;

    /** The time of the last frame that flew, in seconds since the start */
    double FlySeconds = 0.0;

    /** The triangles of each mesh asset that picking or the wireframe needed, by asset */
    TMap<FAssetId, FPickMesh> PickMeshes{};

    /** The other selected entities that a move carries along, with their world transforms when the drag began */
    TArray<MEntity> DragOthers{};
    TArray<FTransform> DragOthersStart{};

    /** True when the drag's transaction is open */
    bool bDragTransaction = false;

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
};
