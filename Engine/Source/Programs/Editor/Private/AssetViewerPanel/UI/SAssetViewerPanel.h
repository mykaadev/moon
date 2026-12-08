#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "Common/Library/FMenus.h"
#include "Common/UI/SEditorPanel.h"
#include "CoreMinimal.h"

// The Asset Viewer panel: one mesh on its own in perspective, lit as the open scene, with its
// collision, sockets, box and file report, under a bar with its name, warnings and Show menu
class SAssetViewerPanel final : public SEditorPanel
{
public: // Functions
    /** The viewer of InEditor */
    explicit SAssetViewerPanel(class MEditor& InEditor);

    /** Releases the picture and the world renderer */
    ~SAssetViewerPanel();

    SAssetViewerPanel(const SAssetViewerPanel&) = delete;
    SAssetViewerPanel& operator=(const SAssetViewerPanel&) = delete;

    /** Draws the mesh into the picture when the panel was drawn this frame; call it after the panels */
    void Render(class MRenderer& Renderer);

private: // Functions
    //~ Begin SEditorPanel
    [[nodiscard]] TArray<FUIPanelDesc> MakeTabs() override;
    void OnStart() override;
    void OnStop() override;
    //~ End SEditorPanel

    /** Draws the panel: the bar, the picture, the words over it, and the mouse's work */
    void Draw();

    /** Draws the bar: the asset's name, the chip that opens its warnings, and the Show menu */
    void DrawBar(const struct FMeshData* Mesh);

    /** Orbits, pans and flies the view with the mouse; F fits the mesh again */
    void HandleMouse(const class SUICanvas& Canvas);

    /** Draws the report at the top left of the picture: what the file holds, and the warnings' table when it is open */
    void DrawReport(const class SUICanvas& Canvas, const struct FMeshData& Mesh);

private: // Variables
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
