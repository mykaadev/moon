#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"
#include "World/Data/FRenderFrame.h"

// The Asset Viewer's library: one mesh on its own in a world of its own, lit by the open
// scene's suns, sky and camera exposure, seen through the viewport's camera and navigation,
// with its collision, sockets and bounds drawn in the scene and what the file holds written
// over it. It opens through the command asset.view
//
//     (void)Editor.GetCommands().Run("asset.view", MCommandArguments().Set("asset", "Meshes/Rover.glb"));
//     const TArray<FDebugShape> Shapes = FAssetViewer::GetShapes(*Mesh, Debug, true);
class FAssetViewer final
{
public: // Functions
    FAssetViewer() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = "Assets.Viewer";

    /** Registers asset.view, which opens the panel on an asset */
    static void Start(FAssetViewerData& Data, class MEditor& Editor);

    /** Removes asset.view and lets the preview world go */
    static void Stop(FAssetViewerData& Data, class MEditor& Editor);

    /** Shows the mesh asset Asset, a path in Content or an id, in a new preview world, and brings the panel to the front; an error for anything but a mesh */
    static TResult<FCommandResult> Open(FAssetViewerData& Data, class MEditor& Editor, FStringView Asset);

    /** A world with only an entity named Name that shows the mesh asset Mesh, at the origin */
    [[nodiscard]] static TUniquePtr<MWorld> MakePreview(FAssetId Mesh, FStringView Name);

    /** Starts a frame of the panel's picture, Size UI pixels large at Density pixels each: a smooth move goes on, the view fits the mesh once it has loaded, and the frame's lines and points are made */
    static void BeginFrame(FAssetViewerData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** Moves the view by what the mouse and the keys did, as the viewport's perspective view moves; F fits the mesh again */
    static void HandleInput(FAssetViewerData& Data, class MEditor& Editor, const FViewportInput& Input, bool bFrame);

    /** The CPU data of the shown mesh; null before it is read */
    [[nodiscard]] static TSharedPtr<const FMeshData> FindMesh(const FAssetViewerData& Data, class MEditor& Editor);

    /** The lines and points Mesh draws at the origin: its collision while Debug shows the static colliders, its sockets while it shows Mesh Sockets, and its box with bBounds */
    [[nodiscard]] static TArray<FDebugShape> GetShapes(const FMeshData& Mesh, const class MDebugDraw* Debug, bool bBounds);

    /** The socket names to write beside their points, in the picture's UI pixels; none behind the view */
    [[nodiscard]] static TArray<FOverlayText> GetSocketLabels(const FAssetViewerData& Data, const FMeshData& Mesh, FColor Color);

    /** The frame to draw in the view Mode: the preview's mesh, lit by the edit world's suns, sky and camera exposure, or a sun and a sky when it has none, never by the play world's; with its collision, sockets and box, and the grid in GridColor when it is shown */
    [[nodiscard]] static FRenderFrame MakeFrame(FAssetViewerData& Data, class MEditor& Editor, ESceneViewMode Mode, FColor GridColor);

    /** The lines written over the picture: what the file holds, its collision as a body would use it, then its warnings when there are any */
    [[nodiscard]] static FString Describe(const FMeshData& Mesh);

    /** The Show menu: Grid and Bounds, then the view modes and the debug drawing, as the viewport's */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs what was chosen in the Show menu: Grid and Bounds change the viewer only; the rest change every view, as in the viewport */
    [[nodiscard]] static FMenus::FRunResult RunMenuItem(FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

    /** Opens or closes the table of the mesh's warnings */
    static void ToggleWarnings(FAssetViewerData& Data) { Data.bShowWarnings = !Data.bShowWarnings; }

    /** True while the table of the mesh's warnings is open */
    [[nodiscard]] static bool AreWarningsShown(const FAssetViewerData& Data) { return Data.bShowWarnings; }

    /** The name of the shown asset's file; empty before one is opened */
    [[nodiscard]] static FString GetTitle(const FAssetViewerData& Data, class MEditor& Editor);

private: // Functions
    /** Fits the view to the mesh; false while the mesh or the picture's size is not there yet */
    static bool FrameMesh(FAssetViewerData& Data, class MEditor& Editor, bool bSmooth);
};
