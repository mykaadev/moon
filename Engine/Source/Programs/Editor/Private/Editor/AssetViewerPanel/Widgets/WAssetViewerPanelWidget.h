#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AssetViewerPanel/Types/FAssetViewerData.h"

// The tab of one open asset: the asset on its own, with its facts in a column on the right
class WAssetViewerPanelWidget final
{
public: // Functions
    /** The tab of the asset Entry in InEditor */
    WAssetViewerPanelWidget(class MEditor& InEditor, const struct FAssetEntry& Entry);

    /** Saves what waits and closes the editor */
    ~WAssetViewerPanelWidget();

    WAssetViewerPanelWidget(const WAssetViewerPanelWidget&) = delete;
    WAssetViewerPanelWidget& operator=(const WAssetViewerPanelWidget&) = delete;

    /** Draws the tab: the bar, then the asset beside the facts column */
    void Draw();

    /** Draws the pictures that the asset's editor shows; call it after the panels */
    void Render(class MRenderer& Renderer);

    /** The asset; invalid once it is gone */
    [[nodiscard]] FAssetId GetAsset() const { return Data.Asset; }

    /** The id of the tab's panel */
    [[nodiscard]] FName GetPanelId() const { return FName::FromRuntime(PanelId); }

    /** The tab's undo history */
    [[nodiscard]] MHistory& GetHistory() { return Data.History; }

    /** True when the tab also changes Asset, another one */
    [[nodiscard]] bool Holds(FAssetId Asset) const { return Data.AssetEditor.IsValid() && Data.AssetEditor->Holds(Asset); }

    /** What the tab says: the type's icon and the asset's name */
    [[nodiscard]] FString GetTitle() const;

    /** Chooses the part of the asset that is called Name, such as a widget of a screen */
    [[nodiscard]] TResult<void> Select(FStringView Name);

    /** Plays the asset once, when it is a sound */
    [[nodiscard]] TResult<FString> Play();

private: // Functions
    /** Reads the asset's file again when it changed while the tab did not show; a change made here comes first */
    void ReadMissed();

    /** Says that the asset has no picture, Size pixels big */
    void DrawNothing(FVector2 Size);

    /** Draws the facts column Size pixels big: icon, name, search and sections */
    void DrawFacts(FVector2 Size);

    /** Draws the facts' sections on one canvas Width pixels wide */
    void DrawSections(const TArray<struct FAssetFactSectionView>& Sections, float Width);

    /** Draws the Import section; a change is saved when the value is let go */
    void DrawImport(const struct FImportSettings& Import, class WAssetFieldsWidget& Fields);

    /** Draws the bar: the asset's name, then a mesh's Show menu or a sound's Play */
    void DrawBar();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The text of the panel's id */
    FString PanelId;

    /** The tab's state, which its library writes and this panel reads */
    FAssetViewerData Data;

    /** The registry's change count when the tab was last drawn */
    uint64 SeenChanges = 0;
};
