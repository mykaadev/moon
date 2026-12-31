#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"
#include "EditorFramework/Views/Objects/MWorldPainter.h"
#include "World/Debug/Types/DebugTypes.h"

// A model on its own in the tab of an asset. It moves with the mouse and shows the view modes and debug drawing as the viewport does
class MModelView final
{
public: // Functions
    /** A view in InEditor without a model yet. With bInSurface it is about a material, so it can show a checker behind it in place of the sockets */
    MModelView(class MEditor& InEditor, bool bInSurface);

    /** Releases the picture */
    ~MModelView();

    MModelView(const MModelView&) = delete;
    MModelView& operator=(const MModelView&) = delete;

    /** Shows the model Mesh in Material, or in its own materials without one */
    void Show(FAssetId Mesh, FAssetId Material = {});

    /** Lights the model as the open scene is lit, or the same way each time */
    void SetSceneLight(bool bScene) { bSceneLight = bScene; }

    /** True while the model is lit as the open scene is */
    [[nodiscard]] bool HasSceneLight() const { return bSceneLight; }

    /** What the file of the model holds; null before it is read */
    [[nodiscard]] TSharedPtr<const FMeshData> FindMesh() const;

    /** Draws the view Size pixels big, and moves it with the mouse */
    void Draw(FVector2 Size);

    /** Draws the items of its Show menu: what only this view shows, the view modes and the debug drawing */
    void DrawShowMenu();

    /** Draws the picture that Draw shows, when it was drawn since the last time */
    void Render(class MRenderer& Renderer);

private: // Functions
    /** Takes the size of the picture, fits a model that was read since, and collects what is drawn over it */
    void BeginFrame(FVector2 Size);

    /** Orbits, pans and flies the view with the mouse; F fits the model again */
    void HandleMouse(const class WUICanvasWidget& Canvas);

    /** Fits the view to the model; false while the model or the size of the picture is not there yet */
    bool Fit(bool bSmooth);

    /** The lines, points and names of Mesh: its collision, its sockets and its box */
    [[nodiscard]] TArray<FDebugShape> MakeShapes(const FMeshData& Mesh) const;

    /** Runs an item of the Show menu; the text to show, empty for none */
    [[nodiscard]] TResult<FString> RunItem(const FMenuItem& Item);

    /** What the item Name of the Show menu switches; null for what this view does not have */
    [[nodiscard]] bool* FindToggle(FStringView Name);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** A world with only the model */
    TUniquePtr<MWorld> World;

    /** The model */
    FAssetId Shown;

    /** The camera, the size of the picture and the navigation */
    FViewportData View;

    /** The size of the model that the view was fitted to, in centimeters; zero before it was read */
    FVector FittedSize;

    /** True for a view that is about a material */
    bool bSurface = false;

    /** What the Show menu switches: the grid on the ground, the box around the model, its sockets, and squares behind it */
    bool bShowGrid = true;
    bool bShowBounds = false;
    bool bShowSockets = true;
    bool bShowChecker = false;

    /** True while it is lit as the open scene is */
    bool bSceneLight = false;

    /** True when it was drawn since the last picture */
    bool bDrawn = false;

    /** What is drawn over the model in this frame */
    TArray<FDebugShape> Shapes;

    /** Draws the world into the picture */
    MWorldPainter Painter;

    /** The picture */
    TUniquePtr<class ATextureAsset> Picture;
};
