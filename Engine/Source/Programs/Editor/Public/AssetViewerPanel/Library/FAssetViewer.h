#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FRenderFrame.h"

// The Asset Viewer's library: one mesh on its own in a world of its own, lit by the open
// scene's suns, sky and camera exposure, moved by the editor's perspective navigation, with its
// collision, sockets and bounds drawn in the scene and what the file holds written over it. It
// opens through the command asset.view
//
//     (void)Editor.GetCommands().Run("asset.view", MCommandArguments().Set("asset", "Meshes/Rover.glb"));
//     const TArray<FDebugShape> Shapes = FAssetViewer::GetShapes(*Mesh, Debug, true, false);
class FAssetViewer final
{
public: // Functions
    FAssetViewer() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = "Assets.Viewer";

    /** Registers asset.view, which opens the panel on an asset */
    static void Start(FAssetViewerData& Data, class MEditor& Editor);

    /** Lets the preview world go */
    static void Stop(FAssetViewerData& Data);

    /**
     * Shows the mesh asset Asset, a path in Content or an id, in a new preview world, and brings the panel to the
     * front; an error for anything but a mesh
     */
    static TResult<FCommandResult> Open(FAssetViewerData& Data, class MEditor& Editor, FStringView Asset);

    /** The preview world Open makes: only an entity named Name that shows the mesh asset Mesh, at the origin */
    [[nodiscard]] static TUniquePtr<MWorld> MakePreview(FAssetId Mesh, FStringView Name);

    /**
     * Starts a frame of the panel's picture, Size UI pixels large at Density pixels each: a smooth move goes on, the
     * view fits the mesh once it has loaded, and the frame's lines and points are made
     */
    static void BeginFrame(FAssetViewerData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** Moves the view by what the mouse and the keys did, with the editor's perspective navigation; bFrame fits the mesh again */
    static void HandleInput(FAssetViewerData& Data, class MEditor& Editor, const FViewportInput& Input, bool bFrame);

    /** The CPU data of the shown mesh; null before it is read */
    [[nodiscard]] static TSharedPtr<const FMeshData> FindMesh(const FAssetViewerData& Data, class MEditor& Editor);

    /**
     * The lines, points and names Mesh draws at the origin: its collision while Debug shows the static colliders, each
     * socket's point, axes and name with bSockets, and its box with bBounds
     */
    [[nodiscard]] static TArray<FDebugShape> GetShapes(const FMeshData& Mesh, const class MDebugDraw* Debug, bool bSockets, bool bBounds);

    /**
     * The frame the preview's mesh is drawn with in the view Mode: lit by the edit world's suns, sky and camera
     * exposure, or a sun and a sky when it has none, never by the play world's; with its collision, sockets and box,
     * and the grid in GridColor when it is shown
     */
    [[nodiscard]] static FRenderFrame MakeFrame(FAssetViewerData& Data, class MEditor& Editor, ESceneViewMode Mode, FColor GridColor);

    /** The Show menu: Grid, Bounds and Sockets, then the view modes and the debug drawing every view shares */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs what was chosen in the Show menu: Grid, Bounds and Sockets change the viewer only; the rest change every view */
    [[nodiscard]] static FRunResult RunMenuItem(
        FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

    /** The name of the shown asset's file; empty before one is opened */
    [[nodiscard]] static FString GetTitle(const FAssetViewerData& Data, class MEditor& Editor);

private: // Functions
    /** Fits the view to the mesh; false while the mesh or the picture's size is not there yet */
    static bool FrameMesh(FAssetViewerData& Data, class MEditor& Editor, bool bSmooth);
};
