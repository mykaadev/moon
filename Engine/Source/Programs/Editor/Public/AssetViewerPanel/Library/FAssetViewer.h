#pragma once

#include "AssetViewerPanel/AssetViewerPanelTypes.h"
#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FRenderFrame.h"

// The Asset Viewer's library: one asset on its own, with a column of facts beside it. A mesh sits
// in a world of its own under a fixed sun and sky, moved by the editor's perspective navigation,
// with its collision, sockets and bounds drawn in the scene; a texture shows its picture, a material its values and a
// sound plays. It opens through the command asset.view
//
//     (void)Editor.GetCommands().Run("asset.view", MCommandArguments().Set("asset", "Rover"));
//     const TArray<FDebugShape> Shapes = FAssetViewer::GetShapes(*Mesh, Debug, true, false, Colors.TextMuted);
//     const TArray<FAssetFactSectionView> Facts = FAssetViewer::GetFacts(Data, Editor);
class FAssetViewer final
{
public: // Functions
    FAssetViewer() = delete;

    /** Registers asset.view, which opens the panel on an asset, through Tool */
    static void Start(class MEditorTool& Tool, FAssetViewerData& Data, class MEditor& Editor);

    /** Stops the sound and lets the preview world go */
    static void Stop(FAssetViewerData& Data, class MEditor& Editor);

    /** Opens Asset, a name, a path in Content or an id, in the viewer: a mesh in a new preview world, with the panel brought to the front */
    static TResult<FCommandResult> Open(FAssetViewerData& Data, class MEditor& Editor, FStringView Asset);

    /** Plays the shown sound once, stopping it first if it plays */
    [[nodiscard]] static FRunResult PlaySound(FAssetViewerData& Data, class MEditor& Editor);

    /** False when the asset belongs to a module, so its values are only shown */
    [[nodiscard]] static bool CanChange(const FAssetViewerData& Data, class MEditor& Editor);

    /** Writes the shown mesh's import settings, Data.Import, into its .meta file */
    [[nodiscard]] static FRunResult SaveImport(const FAssetViewerData& Data, class MEditor& Editor);

    /** Reads the shown material's values into Data, and those of the one it is based on. When that one cannot be read, the
     *  values are the material's own, so it can be based on another */
    static void ReadMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes the shown material's changed values into its file */
    [[nodiscard]] static FRunResult SaveMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** The shown texture's picture; null for other types or before it is read */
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
     * socket's point, axes and name with bSockets, and its box in BoundsColor with bBounds
     */
    [[nodiscard]] static TArray<FDebugShape> GetShapes(
        const FMeshData& Mesh, const class MDebugDraw* Debug, bool bSockets, bool bBounds, FColor BoundsColor);

    /**
     * The frame the preview's mesh is drawn with in the view Mode: under the preview's own sun and sky with automatic
     * exposure, never the open scene's light, so every mesh is seen the same way; with its collision, sockets and
     * box, and the grid in GridColor when it is shown
     */
    [[nodiscard]] static FRenderFrame MakeFrame(FAssetViewerData& Data, const struct FRenderViewDesc& Mode, FColor GridColor);

    /** The Show menu: Grid, Bounds and Sockets, then the view modes and the debug drawing every view shares */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs what was chosen in the Show menu: Grid, Bounds and Sockets change the viewer only; the rest change every view */
    [[nodiscard]] static FRunResult RunMenuItem(
        FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** The ⋯ menu of the shown asset: Browse to Asset, Copy Path, Show in File Manager and Open in Default App */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs an item of the ⋯ menu on the shown asset */
    [[nodiscard]] static FRunResult RunAssetMenuItem(const FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** Empties the viewer when its asset is gone, and reads again its file size and what points at it after a change, and a
     *  material after its file or one it is based on changed */
    static void Refresh(FAssetViewerData& Data, class MEditor& Editor);

    /**
     * The facts column: Asset, then what the type holds (a mesh's Geometry, LODs, Materials, Collision and Warnings,
     * a texture's Image, the file's size for other types), then Used By. A section shows only when it has rows; the
     * search keeps the sections whose name matches and the rows whose label or value does
     */
    [[nodiscard]] static TArray<FAssetFactSectionView> GetFacts(const FAssetViewerData& Data, class MEditor& Editor);

    /** Adds Mesh's Geometry, LODs, Materials, Collision and Warnings to Sections; the caller drops the empty ones */
    static void AddMeshFacts(TArray<FAssetFactSectionView>& Sections, const FMeshData& Mesh, const FAssetViewerData& Data);

    /** Folds the facts section Name shut, or opens it when it is folded */
    static void ToggleFolded(FAssetViewerData& Data, FStringView Name);

    /** The background color of the preview's picture, near black as the scene view's */
    [[nodiscard]] static FColor GetBackground();

    /** The shown asset's name, without extension; empty before one is opened */
    [[nodiscard]] static FString GetTitle(const FAssetViewerData& Data, class MEditor& Editor);

private: // Functions
    /** Fits the view to the mesh; false while the mesh or the picture's size is not there yet */
    static bool FrameMesh(FAssetViewerData& Data, class MEditor& Editor, bool bSmooth);

    /** The Used By section: each asset whose file points at the shown one, once, with how often in its tooltip */
    [[nodiscard]] static FAssetFactSectionView MakeUsers(const FAssetViewerData& Data, class MEditor& Editor);
};
