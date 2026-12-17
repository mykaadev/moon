#pragma once

#include "AssetViewerPanel/Data/FAssetViewerData.h"
#include "CoreMinimal.h"

// The tab of one open asset: the asset on its own, with its facts in a column on the right
class SAssetViewerPanel final
{
public: // Functions
    /** The tab of the asset Entry in InEditor */
    SAssetViewerPanel(class MEditor& InEditor, const struct FAssetEntry& Entry);

    /** Saves what waits, and releases the picture and the world renderer */
    ~SAssetViewerPanel();

    SAssetViewerPanel(const SAssetViewerPanel&) = delete;
    SAssetViewerPanel& operator=(const SAssetViewerPanel&) = delete;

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

    /** Plays the asset once, when it is a sound */
    [[nodiscard]] TResult<FString> Play();

private: // Functions
    /** Draws the picture Size pixels big, the sockets' names over it, and the mouse's work */
    void DrawPicture(FVector2 Size);

    /** Draws the facts column Size pixels big: icon, name, search and sections */
    void DrawFacts(FVector2 Size);

    /** Draws the facts' sections on one canvas Width pixels wide */
    void DrawSections(const TArray<struct FAssetFactSectionView>& Sections, float Width);

    /** Draws the Import section; a change is saved when the value is let go */
    void DrawImport(const struct FImportSettings& Import, class SAssetFields& Fields);

    /** Draws a material's Values section; saves once its field is let go */
    void DrawMaterial(class SAssetFields& Fields);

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

    /** The text of the panel's id */
    FString PanelId;

    /** The tab's state, which its library writes and this panel reads */
    FAssetViewerData Data;

    /** Draws the mesh and the debug drawing; made for the first picture */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The picture the mesh is drawn into */
    TUniquePtr<class MTexture> Picture;

    /** True when the panel was drawn this frame, so its picture is seen */
    bool bDrawn = false;

    /** True when the panel had the keyboard the last time it was drawn */
    bool bFocused = false;
};
