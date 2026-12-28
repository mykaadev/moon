#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Editor/AssetViewerPanel/Types/AssetViewerPanelTypes.h"
#include "Editor/AssetViewerPanel/Types/FAssetViewerData.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "Rendering/Types/FRenderFrame.h"

// The library of an open asset's tab: the asset on its own with a column of facts
class LAssetViewerLibrary final
{
public: // Variables
    /** The name of each shape made in code that a material is shown on, in the order of EMaterialShape */
    static constexpr FStringView MaterialShapes[] = {"Sphere", "Cube", "Plane", "Cylinder"};

public: // Functions
    LAssetViewerLibrary() = delete;

    /** Opens the asset of Entry into Data, with a preview world or its type's own editor */
    static void Open(FAssetViewerData& Data, class MEditor& Editor, const FAssetEntry& Entry);

    /** Saves what waits, stops the sound and lets the preview world go */
    static void Stop(FAssetViewerData& Data, class MEditor& Editor);

    /** Reads how the shown asset is imported into Data */
    static void ReadImport(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes Data.Meta's import settings into the head of the shown asset's file as an undoable change */
    [[nodiscard]] static TResult<FString> SaveImport(FAssetViewerData& Data, class MEditor& Editor);

    /** What looks wrong with the shown mesh's size and how to fix it */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FAssetViewerData& Data, class MEditor& Editor);

    /** The same for a mesh that measures Size, in centimeters */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FVector& Size);

    /** Imports the shown mesh Factor times larger than now; the text to show */
    [[nodiscard]] static TResult<FString> ScaleImport(FAssetViewerData& Data, class MEditor& Editor, float Factor);

    /** Reads the shown material's values into Data, and those of its base */
    static void ReadMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes the shown material's changed values into its file, as an undoable change */
    [[nodiscard]] static TResult<FString> SaveMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes what Values changes of Base into the file of the material Id, as an undoable change */
    [[nodiscard]] static TResult<void> WriteMaterial(class MEditor& Editor, FAssetId Id, const FMaterial& Values, const FMaterial& Base);

    /** Notes that Data.Material changed and redraws everything showing it */
    static void ChangeMaterial(FAssetViewerData& Data, class MEditor& Editor);

    /** Shows the material on Shape, or on the project's Mesh */
    static void ShowOn(FAssetViewerData& Data, class MEditor& Editor, EMaterialShape Shape, FAssetId Mesh = {});


    /** The shown texture's picture; null for other types or before it is read */
    [[nodiscard]] static TSharedPtr<class ATextureAsset> FindPicture(const FAssetViewerData& Data, class MEditor& Editor);

    /** The preview world Open makes: one entity named Name showing Mesh at the origin */
    [[nodiscard]] static TUniquePtr<MWorld> MakePreview(FAssetId Mesh, FStringView Name, FAssetId Material = {});

    /** Starts a frame of the panel's picture, Size UI pixels at Density pixels each */
    static void BeginFrame(FAssetViewerData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** Moves the view by the mouse and key input with perspective navigation */
    static void HandleInput(FAssetViewerData& Data, class MEditor& Editor, const FViewportInput& Input, bool bFrame);

    /** The CPU data of the mesh in the picture; null before it is read */
    [[nodiscard]] static TSharedPtr<const FMeshData> FindMesh(const FAssetViewerData& Data, class MEditor& Editor);

    /** The lines, points and names Mesh draws at the origin: collision, sockets and its box */
    [[nodiscard]] static TArray<FDebugShape> GetShapes(
        const FMeshData& Mesh, const class SDebugDrawSubsystem* Debug, bool bSockets, bool bBounds, FColor BoundsColor);

    /** The frame the preview mesh is drawn with in view Mode, lit by the studio or the open scene */
    [[nodiscard]] static FRenderFrame MakeFrame(
        FAssetViewerData& Data, class MEditor& Editor, const struct FRenderViewDesc& Mode, FColor GridColor);

    /** The Show menu: Grid, Bounds, Sockets or a material's Checker, then the debug drawing */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs what was chosen in the Show menu; Grid, Bounds and Sockets change only the viewer */
    [[nodiscard]] static TResult<FString> RunMenuItem(
        FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** The ⋯ menu of the shown asset: Show in Content Browser, Copy Path, Show in File Manager */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs an item of the ⋯ menu on the shown asset; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunAssetMenuItem(const FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** Rereads what changed outside the tab; Data has no asset any more once it is gone */
    static void Refresh(FAssetViewerData& Data, class MEditor& Editor);

    /** The facts column: Asset, type details, then Used By; a section shows only with rows */
    [[nodiscard]] static TArray<FAssetFactSectionView> GetFacts(const FAssetViewerData& Data, class MEditor& Editor);

    /** Adds the sound's length, channels and rate to Section */
    static void AddSoundFacts(FAssetFactSectionView& Section, const FAssetViewerData& Data, class MEditor& Editor);

    /** Adds Mesh's Geometry, Materials, Collision and Warnings to Sections */
    static void AddMeshFacts(TArray<FAssetFactSectionView>& Sections, const FMeshData& Mesh, const FAssetViewerData& Data);

    /** The background color of the preview's picture, near black as the scene view's */
    [[nodiscard]] static FColor GetBackground();

    /** The shown asset's name, without extension; empty before one is opened */
    [[nodiscard]] static FString GetTitle(const FAssetViewerData& Data, class MEditor& Editor);

private: // Functions
    /** The mesh in the picture: the shown one, or what the material is shown on */
    [[nodiscard]] static FAssetId GetShownMesh(const FAssetViewerData& Data);

    /** The id of a Shape that is made in code */
    [[nodiscard]] static FAssetId GetShapeId(EMaterialShape Shape);

    /** The corners and triangles of a Shape that is made in code */
    [[nodiscard]] static FMeshData MakeShape(EMaterialShape Shape);

    /** Asks for the mesh in the picture, making it first when it is a shape made in code */
    static void RequestShown(const FAssetViewerData& Data, class MEditor& Editor);

    /** Fits the view to the mesh; false while the mesh or the picture's size is not there yet */
    static bool FrameMesh(FAssetViewerData& Data, class MEditor& Editor, bool bSmooth);

    /** Adds a row to Section: Label, its Value, and Tooltip when hovered */
    static void AddFact(FAssetFactSectionView& Section, FString Label, FString Value, FString Tooltip = {});

    /** Adds the warning Text to Section, as a row of its own without a label */
    static void AddWarning(FAssetFactSectionView& Section, FString Text);

    /** The Used By section: each asset whose file points at the shown one, once */
    [[nodiscard]] static FAssetFactSectionView MakeUsers(const FAssetViewerData& Data, class MEditor& Editor);
};
