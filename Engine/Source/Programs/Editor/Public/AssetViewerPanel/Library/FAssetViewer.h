#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FRenderFrame.h"

// The Asset Viewer's library: one asset on its own. A mesh sits in a world of its own, lit by the
// open scene's suns, sky and camera exposure, moved by the editor's perspective navigation, with
// its collision, sockets and bounds drawn in the scene and what the file holds written over it; a
// texture shows its picture and a sound plays. The command asset.open opens every kind: scenes
// and prefabs where they are edited, the rest here
//
//     (void)Editor.GetCommands().Run("asset.open", MCommandArguments().Set("asset", "Meshes/Rover"));
//     const TArray<FDebugShape> Shapes = FAssetViewer::GetShapes(*Mesh, Debug, true, false);
class FAssetViewer final
{
public: // Functions
    FAssetViewer() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = "Assets.Viewer";

    /** Registers asset.open, which opens an asset */
    static void Start(FAssetViewerData& Data, class MEditor& Editor);

    /** Stops the sound and lets the preview world go */
    static void Stop(FAssetViewerData& Data, class MEditor& Editor);

    /**
     * Opens Asset, a path in Content or an id: a scene in the viewport and a prefab in a tab of its own, both refused
     * while playing; anything else in the viewer, a mesh in a new preview world, with the panel brought to the front
     */
    static TResult<FCommandResult> Open(FAssetViewerData& Data, class MEditor& Editor, FStringView Asset);

    /** Plays the shown sound once, stopping it first if it plays */
    [[nodiscard]] static FRunResult PlaySound(FAssetViewerData& Data, class MEditor& Editor);

    /** The shown texture's picture; null for other kinds or before it is read */
    [[nodiscard]] static TSharedPtr<class MTexture> FindPicture(const FAssetViewerData& Data, class MEditor& Editor);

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

    /** The shown asset's name, without extension; empty before one is opened */
    [[nodiscard]] static FString GetTitle(const FAssetViewerData& Data, class MEditor& Editor);

private: // Functions
    /** Fits the view to the mesh; false while the mesh or the picture's size is not there yet */
    static bool FrameMesh(FAssetViewerData& Data, class MEditor& Editor, bool bSmooth);
};
