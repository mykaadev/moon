#pragma once

#include "CoreMinimal.h"
#include "OutlinerPanel/Data/FOutlinerData.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Outliner panel (Scene.Outliner), as the Main board draws it: a Filter menu (show only
// unsaved entities, entities with problems or prefab instances; types; folders), a search by
// name, type or id, + to add an entity, and a More menu (the Type and Id columns, folding
// everything); chips for the filters on; then a table with the visibility in the viewport
// and the label with its folder or parent tree. A dot marks an unsaved entity and a sign an
// entity with a problem. A selection made elsewhere unfolds and scrolls to its row once. The
// foot counts what shows, what is unsaved and what is selected. A right-click opens a menu of
// commands for an entity, a folder or the empty space; F2 renames the selected entity in
// place. Beside it, the Scenes panel lists the project's scenes
class SOutlinerPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Outliner;

    /** The Outliner of InEditor */
    explicit SOutlinerPanel(class MEditor& InEditor);

    /** Stops what the tool started */
    ~SOutlinerPanel() override;

private:
    /** Draws the panel */
    void Draw();

    /** Draws the bar: Filter and its menu, the search, +, the More menu and the world's tag */
    void DrawBar(const FOutlinerList& List);

    /** Draws the table of folders and entities */
    void DrawTable(const FOutlinerList& List);

    /** Opens and draws the menus of the rows and of the empty space */
    void DrawMenus();

    /** Draws what the list says when it has nothing to show */
    void DrawEmptyNote(const FOutlinerList& List);

    /** Draws the foot: what shows, what is unsaved, what is selected */
    void DrawFoot(const FOutlinerList& List);

    /** Draws the Scenes panel: the project's scenes */
    void DrawScenes();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<struct FMenuItem>& Items);

    /** Draws the row of an entity, Depth steps in */
    void DrawEntityRow(const FOutlinerEntityView& Row, int32 Depth);

    /** Draws the label cell of an entity's row, Depth steps in */
    void DrawEntityLabel(const FOutlinerEntityView& Row, int32 Depth);

    /** Draws the row of a folder */
    void DrawFolderRow(const FOutlinerFolderView& Folder);

    /** Draws the field that renames Entity in place */
    void DrawRenameField(MEntity Entity);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The Outliner's state */
    FOutlinerData Data;

    /** The entity whose row was right-clicked */
    MEntity ContextEntity;

    /** The folder whose row was right-clicked */
    FString ContextFolder;

    /** The menu to open in this frame, until it opens */
    FStringView OpenMenu;
};
