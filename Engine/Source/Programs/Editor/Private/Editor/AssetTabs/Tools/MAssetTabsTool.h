#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The open assets other than scenes and prefabs, each in a tab of its own
class MAssetTabsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Assets.Tabs");

    /** The tabs of InEditor, none open yet */
    explicit MAssetTabsTool(class MEditor& InEditor);

    /** Closes every tab */
    ~MAssetTabsTool() override;

    /** Lets go of the tabs that were closed and of those whose asset is gone */
    void Update() override;

    /** Draws the pictures of the tabs that show */
    void Render(class MRenderer& Renderer) override;

    /** Opens Asset, a name, a path in Content or an id, or shows its tab when it is open; Part is what to choose in it, such as a widget */
    TResult<FCommandResult> Open(FStringView Asset, FStringView Part = {});

    /** Closes the tab of Asset, keeping what it changed */
    void Close(FAssetId Asset);

    /** The assets that are open, in the order they were opened */
    [[nodiscard]] TArray<FAssetId> GetOpen() const;

    /** The asset that the tab panel Panel shows; none for another panel */
    [[nodiscard]] FAssetId FindAsset(FName Panel) const;

    /** The asset whose tab hides the viewport; invalid for none */
    [[nodiscard]] FAssetId FindViewed() const;

    /** The asset whose tab is in front: the last one with the keyboard, or the one that hides the viewport; invalid while the scene is */
    [[nodiscard]] FAssetId FindActive() const;

    /** The undo history that takes back changes of Asset: that of the tab in front when it holds Asset, else of its own tab; or null */
    [[nodiscard]] class MHistory* FindHistory(FAssetId Asset) const;

    /** The undo history of each tab, in the order they were opened */
    [[nodiscard]] TArray<class MHistory*> GetHistories() const;

private: // Functions
    /** Registers asset.open, asset.view, asset.play and material.makegraph */
    void RegisterCommands();

    /** Opens asset of Arguments where it is edited, for asset.open */
    TResult<FCommandResult> RunOpenAsset(const FCommandArguments& Arguments);

    /** Plays the sound in the active tab, or the one opened last */
    [[nodiscard]] TResult<FCommandResult> RunPlay();

    /** The tab of Asset, or null when it is not open */
    [[nodiscard]] class WAssetViewerPanelWidget* FindTab(FAssetId Asset) const;

    /** Registers the panel of Tab, opened in front */
    void ShowNew(WAssetViewerPanelWidget& Tab, const struct FAssetEntry& Entry);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tabs, in the order they were opened */
    TArray<TUniquePtr<WAssetViewerPanelWidget>> Tabs;

    /** The asset whose tab had the keyboard after every tab and panel of the scene; invalid when one of the scene had it */
    FAssetId Front;
};
