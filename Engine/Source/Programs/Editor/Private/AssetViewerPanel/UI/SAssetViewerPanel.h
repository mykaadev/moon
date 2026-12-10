#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "Common/Library/FMenus.h"
#include "Common/UI/SEditorPanel.h"
#include "CoreMinimal.h"

// The Asset Viewer panel: one asset on its own under a bar with its name. A mesh is drawn in
// perspective, lit as the open scene, with its collision, sockets, box and file report, its
// warnings and a Show menu; a texture shows its picture and a sound has Play
class SAssetViewerPanel final : public SEditorPanel
{
public: // Functions
    /** The viewer of InEditor */
    explicit SAssetViewerPanel(class MEditor& InEditor);

    /** Releases the picture and the world renderer */
    ~SAssetViewerPanel();

    /** Draws the mesh into the picture when the panel was drawn this frame; call it after the panels */
    void Render(class MRenderer& Renderer);

    /** The shown asset; none before one is opened */
    [[nodiscard]] FAssetId GetAsset() const { return Data.Asset; }

private: // Functions
    //~ Begin SEditorPanel
    [[nodiscard]] TArray<FUIPanelDesc> MakeTabs() override;
    void OnStart() override;
    void OnStop() override;
    //~ End SEditorPanel

    /** Draws the panel: the bar, the picture, the words over it, and the mouse's work */
    void Draw();

    /** Draws what is shown without a preview world: a texture's picture, or one line saying what to do */
    void DrawFlat(const class SUICanvas& Canvas);

    /** Draws a checker of two shades from Min to Max, behind a picture */
    static void DrawChecker(const class SUICanvas& Canvas, FVector2 Min, FVector2 Max);

    /** Draws the bar: the asset's name, then a mesh's warnings chip and Show menu, or a sound's Play */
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
