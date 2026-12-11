#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Panels/UI/SEditorPanel.h"

// The Asset Viewer panel: one asset on its own under a bar with its name, and its facts in a
// column on the right. A mesh is drawn in perspective under a fixed sun and sky, with its
// collision, sockets, box and a Show menu; a texture shows its picture and a sound has Play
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

    /** Draws the panel: the bar, then the picture beside the facts column */
    void Draw();

    /** Draws the picture Size pixels big, the sockets' names over it, and the mouse's work */
    void DrawPicture(FVector2 Size);

    /** Draws the facts column Size pixels big: the kind's icon and the name, the search, and the sections */
    void DrawFacts(FVector2 Size);

    /** Draws the facts' sections on one canvas Width pixels wide: a header each that folds it, then its rows */
    void DrawSections(const TArray<struct FAssetFactSectionView>& Sections, float Width);

    /** Draws a mesh's Import section Width pixels wide, a header as the facts' sections have over its fields; saves a change at once */
    void DrawImport(float Width);

    /** Draws a section's header row Width pixels wide at Top of Canvas; a click folds or opens the section Name */
    void DrawSectionHeader(const class SUICanvas& Canvas, FStringView Name, bool bFolded, float Top, float Width);

    /** Draws what is shown without a preview world: a texture's picture, or one line saying what to do */
    void DrawFlat(const class SUICanvas& Canvas);

    /** Draws a checker of two shades from Min to Max, behind a picture */
    static void DrawChecker(const class SUICanvas& Canvas, FVector2 Min, FVector2 Max);

    /** Draws the bar: the asset's name, then a mesh's Show menu or a sound's Play */
    void DrawBar();

    /** Orbits, pans and flies the view with the mouse; F fits the mesh again */
    void HandleMouse(const class SUICanvas& Canvas);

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
};
