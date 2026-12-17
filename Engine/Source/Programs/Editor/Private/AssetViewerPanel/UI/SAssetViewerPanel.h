#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Asset Viewer panel: one asset on its own under a bar with its name, and its facts in a
// column on the right. A mesh is drawn in perspective under a fixed sun and sky, with its
// collision, sockets, box and a Show menu; a texture shows its picture and a sound has Play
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

    /** Draws the facts column Size pixels big: the type's icon and the name, the search, and the sections */
    void DrawFacts(FVector2 Size);

    /** Draws the facts' sections on one canvas Width pixels wide: a header each that folds it, then its rows */
    void DrawSections(const TArray<struct FAssetFactSectionView>& Sections, float Width);

    /** Draws the Import section Width pixels wide, with a question under it when a mesh's size looks wrong; a change is
     *  saved once, when the value is let go */
    void DrawImport(const struct FImportSettings& Import, float Width);

    /** Draws a material's Values section Width pixels wide; saves a change once its field is let go, so a held slider
     *  writes the file once */
    void DrawMaterial(float Width);

    /** Draws the options of the chosen context, action and key of an .input file, Width pixels wide; saves a change once its
     *  field is let go */
    void DrawInput(float Width);

    /** Draws the section Name, a header as the facts' sections have over the fields of Struct in Object, Width pixels wide,
     *  disabled for an asset that cannot change; true when a value changed */
    [[nodiscard]] bool DrawFields(FStringView Name, const struct FStructInfo& Struct, void* Object,
        const struct FPropertyGridContext& Context, float Width);

    /** Draws a section's header row Width pixels wide at Top of Canvas; a click folds or opens the section Name */
    void DrawSectionHeader(const class SUICanvas& Canvas, FStringView Name, bool bFolded, float Top, float Width);

    /** Draws what is shown without a preview world: a texture's picture, a material's color, or one line saying what to do */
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
