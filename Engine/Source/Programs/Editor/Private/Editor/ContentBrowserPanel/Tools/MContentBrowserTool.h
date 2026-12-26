#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ContentBrowserPanel/Types/FContentBrowserData.h"
#include "Editor/ContentBrowserPanel/Widgets/WContentBrowserPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Content Browser panel (Assets.ContentBrowser): folder tree, asset tiles and details
class MContentBrowserTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::ContentBrowser;

    /** The content browser of InEditor */
    explicit MContentBrowserTool(class MEditor& InEditor);

    /** Takes the files that came in, whether the panel shows or not */
    void Update() override;

    /** Shows the folder of the asset Id and selects it */
    void BrowseTo(FAssetId Id);

    /** The selected asset, the last clicked of several; not valid when none is */
    [[nodiscard]] FAssetId GetSelected() const { return Data.Selected; }

    /** True when the asset Id is selected, alone or with others */
    [[nodiscard]] bool IsSelected(FAssetId Id) const { return Data.SelectedSet.Contains(Id); }

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The browser's state */
    FContentBrowserData Data;

    /** Draws the panel */
    WContentBrowserPanelWidget Widget;
};
