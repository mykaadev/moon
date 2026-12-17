#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Asset Viewer panel: one asset on its own with its facts in a column on the right
class SAssetViewerPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::AssetViewer;

    /** The viewer of InEditor */
    explicit SAssetViewerPanel(class MEditor& InEditor);

    /** Releases the picture and the world renderer */
    ~SAssetViewerPanel() override;

    /** Draws the mesh into the picture when the panel was drawn this frame; call it after the panels */
    void Render(class MRenderer& Renderer) override;

    /** The shown asset; none before one is opened */
    [[nodiscard]] FAssetId GetAsset() const { return Data.Asset; }

private: // Functions
    /** Draws the panel: the bar, then the picture beside the facts column */
    void Draw();

    /** Draws the picture Size pixels big, the sockets' names over it, and the mouse's work */
    void DrawPicture(FVector2 Size);

    /** Draws the facts column Size pixels big: icon, name, search and sections */
    void DrawFacts(FVector2 Size);

    /** Draws the facts' sections on one canvas Width pixels wide */
    void DrawSections(const TArray<struct FAssetFactSectionView>& Sections, float Width);

    /** Draws the Import section Width pixels wide; a change is saved when the value is let go */
    void DrawImport(const struct FImportSettings& Import, float Width);

    /** Draws a material's Values section Width pixels wide; saves once its field is let go */
    void DrawMaterial(float Width);

    /** Draws the options of the chosen context, action and key of an .input file */
    void DrawInput(float Width);

    /** Draws the section Name over the fields of Struct in Object; true when a value changed */
    [[nodiscard]] bool DrawFields(FStringView Name, const struct FStructInfo& Struct, void* Object,
        const struct FPropertyGridContext& Context, float Width);

    /** Draws a section's header row Width pixels wide; a click folds or opens it */
    void DrawSectionHeader(const class SUICanvas& Canvas, FStringView Name, bool bFolded, float Top, float Width);

    /** Draws what needs no preview world: a texture's picture, a material's color, or help */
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
