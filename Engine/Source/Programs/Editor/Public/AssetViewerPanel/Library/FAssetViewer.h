#pragma once

#include "AssetViewerPanel/AssetViewerPanelTypes.h"
#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FRenderFrame.h"

// The Asset Viewer's library: one asset on its own, with a column of facts beside it. A mesh sits
// in a world of its own under a fixed sun and sky, moved by the editor's perspective navigation,
// with its collision, sockets and bounds drawn in the scene; a texture shows its picture, a material sits on a
// ball beside its values, and a sound plays. It opens through the command asset.view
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

    /** Opens Asset, a name, a path in Content or an id, in the viewer: a mesh, or a ball of a material, in a new preview world, with the panel brought to the front */
    static TResult<FCommandResult> Open(FAssetViewerData& Data, class MEditor& Editor, FStringView Asset);

    /** Plays the shown sound once, stopping it first if it plays; no text to show, or why it cannot be read */
    [[nodiscard]] static TResult<FString> PlaySound(FAssetViewerData& Data, class MEditor& Editor);

    /** False when the asset belongs to a module, so its values are only shown */
    [[nodiscard]] static bool CanChange(const FAssetViewerData& Data, class MEditor& Editor);

    /** Reads how the shown asset is imported into Data */
    static void ReadImport(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes the import settings in Data.Meta into the shown asset's .meta file, as a change that undo takes back; the
     *  text to show. Everything that uses the asset then shows it that way */
    [[nodiscard]] static TResult<FString> SaveImport(FAssetViewerData& Data, class MEditor& Editor);

    /** What looks wrong with the size of the shown mesh and how to put it right; unset when nothing does or it cannot
     *  change */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FAssetViewerData& Data, class MEditor& Editor);

    /** The same for a mesh that measures Size, in centimeters */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FVector& Size);

    /** Imports the shown mesh Factor times larger than now; the text to show */
    [[nodiscard]] static TResult<FString> ScaleImport(FAssetViewerData& Data, class MEditor& Editor, float Factor);

    /** Reads the shown material's values into Data, and those of the one it is based on. When that one cannot be read, the
     *  values are the material's own, so it can be based on another */
    static void ReadMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes the shown material's changed values into its file, as a change that undo takes back; the text to show */
    [[nodiscard]] static TResult<FString> SaveMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** Notes that Data.Material changed, and draws everything that shows the material with the new values at once; its file
     *  gets them with SaveMaterial */
    static void ChangeMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** The shown texture's picture; null for other types or before it is read */
    [[nodiscard]] static TSharedPtr<class MTexture> FindPicture(const FAssetViewerData& Data, class MEditor& Editor);

    /** The preview world Open makes: only an entity named Name that shows the mesh Mesh, at the origin, all of it in
     *  Material when that is valid */
    [[nodiscard]] static TUniquePtr<MWorld> MakePreview(FAssetId Mesh, FStringView Name, FAssetId Material = {});

    /**
     * Starts a frame of the panel's picture, Size UI pixels large at Density pixels each: a smooth move goes on, the
     * view fits the mesh once it has loaded, and the frame's lines and points are made
     */
    static void BeginFrame(FAssetViewerData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** Moves the view by what the mouse and the keys did, with the editor's perspective navigation; bFrame fits the mesh again */
    static void HandleInput(FAssetViewerData& Data, class MEditor& Editor, const FViewportInput& Input, bool bFrame);

    /** The CPU data of the mesh in the picture, the ball for a material; null before it is read */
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

    /**
     * Runs what was chosen in the Show menu: Grid, Bounds and Sockets change the viewer only; the rest change every
     * view. The text to show, empty for none
     */
    [[nodiscard]] static TResult<FString> RunMenuItem(
        FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** The ⋯ menu of the shown asset: Browse to Asset, Copy Path, Show in File Manager and Open in Default App */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs an item of the ⋯ menu on the shown asset; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunAssetMenuItem(const FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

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
    /** The mesh in the picture: the shown one, or the ball for a material */
    [[nodiscard]] static FAssetId GetShownMesh(const FAssetViewerData& Data);

    /** The ball that a material is shown on, made in code the first time one opens */
    [[nodiscard]] static FAssetId GetBall();

    /** Fits the view to the mesh; false while the mesh or the picture's size is not there yet */
    static bool FrameMesh(FAssetViewerData& Data, class MEditor& Editor, bool bSmooth);

    /** Adds a row to Section: Label, its Value, and Tooltip when hovered */
    static void AddFact(FAssetFactSectionView& Section, FString Label, FString Value, FString Tooltip = {});

    /** Adds the warning Text to Section, as a row of its own without a label */
    static void AddWarning(FAssetFactSectionView& Section, FString Text);

    /** The Used By section: each asset whose file points at the shown one, once, with how often in its tooltip */
    [[nodiscard]] static FAssetFactSectionView MakeUsers(const FAssetViewerData& Data, class MEditor& Editor);
};
