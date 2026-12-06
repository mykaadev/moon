#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"

// The Asset Viewer panel (Assets.Viewer): a bar with the asset's name, its warnings' chip and the
// Show menu, then one mesh on its own in perspective, lit as the open scene lights, with the
// grid, its collision, sockets and box drawn in the scene and what its file holds written at the
// top left, its warnings in a table that opens. The mouse orbits, pans and flies the view. It
// draws and renders; its library decides what is drawn
class SAssetViewerPanel final
{
public: // Functions
    /** The viewer of InEditor */
    explicit SAssetViewerPanel(class MEditor& InEditor);

    /** Releases the picture and the world renderer */
    ~SAssetViewerPanel();

    SAssetViewerPanel(const SAssetViewerPanel&) = delete;
    SAssetViewerPanel& operator=(const SAssetViewerPanel&) = delete;

    /** Registers the panel and asset.view */
    void Start();

    /** Removes them */
    void Stop();

    /** Draws the mesh into the picture, when the panel was drawn this frame. The editor calls it once per frame, after the panels were laid out */
    void Render(class MRenderer& Renderer);

private: // Functions
    /** Draws the panel: the bar, the picture, the words over it, and the mouse's work */
    void Draw();

    /** Draws the report at the top left of the picture: what the file holds, and the warnings' table when it is open */
    void DrawReport(const class SUICanvas& Canvas, const struct FMeshData& Mesh);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The viewer's state, which its library writes and this panel reads */
    FAssetViewerData Data;

    /** Draws the mesh and the debug drawing */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The picture the mesh is drawn into */
    TUniquePtr<class MTexture> Picture;

    /** True when the panel was drawn this frame, so its picture is seen */
    bool bDrawn = false;

    /** True while the table of the mesh's warnings is open */
    bool bShowWarnings = false;
};
