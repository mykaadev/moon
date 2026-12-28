#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AssetViewerPanel/Types/FAssetViewerData.h"

// The tab of one open asset: the asset on its own, with its facts in a column on the right
class WAssetViewerPanelWidget final
{
public: // Functions
    /** The tab of the asset Entry in InEditor */
    WAssetViewerPanelWidget(class MEditor& InEditor, const struct FAssetEntry& Entry);

    /** Saves what waits, and releases the picture and the world renderer */
    ~WAssetViewerPanelWidget();

    WAssetViewerPanelWidget(const WAssetViewerPanelWidget&) = delete;
    WAssetViewerPanelWidget& operator=(const WAssetViewerPanelWidget&) = delete;

    /** Draws the tab: the bar, then the asset beside the facts column */
    void Draw();

    /** Draws the mesh into the picture when the tab was drawn this frame; call it after the panels */
    void Render(class MRenderer& Renderer);

    /** The asset; invalid once it is gone */
    [[nodiscard]] FAssetId GetAsset() const { return Data.Asset; }

    /** The id of the tab's panel */
    [[nodiscard]] FName GetPanelId() const { return FName::FromRuntime(PanelId); }

    /** True when the tab had the keyboard the last time it was drawn */
    [[nodiscard]] bool HadFocus() const { return bFocused; }

    /** What the tab says: the type's icon and the asset's name */
    [[nodiscard]] FString GetTitle() const;

    /** Chooses the part of the asset that is called Name, such as a widget of a screen */
    [[nodiscard]] TResult<void> Select(FStringView Name);

    /** Plays the asset once, when it is a sound */
    [[nodiscard]] TResult<FString> Play();

private: // Functions
    /** Reads the asset's file again when it changed while the tab did not show; a change made here comes first */
    void ReadMissed();

    /** Draws the picture Size pixels big, the sockets' names over it, and the mouse's work */
    void DrawPicture(FVector2 Size);

    /** Draws the facts column Size pixels big: icon, name, search and sections */
    void DrawFacts(FVector2 Size);

    /** Draws the facts' sections on one canvas Width pixels wide */
    void DrawSections(const TArray<struct FAssetFactSectionView>& Sections, float Width);

    /** Draws the Import section; a change is saved when the value is let go */
    void DrawImport(const struct FImportSettings& Import, class WAssetFieldsWidget& Fields);

    /** Draws a material's Values section; saves once its field is let go */
    void DrawMaterial(class WAssetFieldsWidget& Fields);

    /** Draws the named values of a material's graph; true when one changed */
    [[nodiscard]] bool DrawGraphValues(WAssetFieldsWidget& Fields, const struct FPropertyGridContext& Context, float Width);

    /** Draws the fields of Shown, and saves it once a value is let go */
    static void DrawEditorFields(MAssetEditor& Shown, WAssetFieldsWidget& Fields);

    /** Draws the switch between the values of a material and its graph */
    void DrawGraphSwitch();

    /** Draws one line that says what there is to do, for an asset without a picture */
    void DrawFlat(const class WUICanvasWidget& Canvas);

    /** Draws the bar: the asset's name, then a mesh's Show menu or a sound's Play */
    void DrawBar();

    /** Draws what a material is shown on, and its light */
    void DrawMaterialBar();

    /** Orbits, pans and flies the view with the mouse; F fits the mesh again */
    void HandleMouse(const class WUICanvasWidget& Canvas);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The text of the panel's id */
    FString PanelId;

    /** The tab's state, which its library writes and this panel reads */
    FAssetViewerData Data;

    /** The registry's change count when the tab was last drawn */
    uint64 SeenChanges = 0;

    /** Draws the mesh and the debug drawing; made for the first picture */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The picture the mesh is drawn into */
    TUniquePtr<class ATextureAsset> Picture;

    /** True when the panel was drawn this frame, so its picture is seen */
    bool bDrawn = false;

    /** True when the panel had the keyboard the last time it was drawn */
    bool bFocused = false;
};
