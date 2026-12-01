#pragma once

#include "CoreMinimal.h"
#include "OutlinerPanel/Data/OutlinerData.h"

// The Outliner panel (Scene.Outliner), as the Main board draws it: a Filter menu (show only
// unsaved entities, entities with problems or prefab instances; types; folders and the Id
// column), a search by name, type or id, and + to add an entity; chips for the filters on;
// then a table with the visibility in the viewport, the label with its folder or parent
// tree, the type and the id. A dot marks an unsaved entity and a sign an entity with a
// problem. The foot counts what shows, what is unsaved and what is selected. A right-click
// opens a menu of commands for an entity, a folder or the empty space; F2 renames the selected
// entity in place. Beside it, the Scenes panel lists the project's scenes
//
// It only draws: the Outliner's state is FOutlinerData, which it reads and changes through the
// FOutliner library
//
// Owner of:   the Outliner's state (through the library only), and which menu the last right click asked for
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the FOutliner library, the UI layer
// Saved:      nothing
class SOutlinerPanel final
{
public: // Functions
    /** The Outliner of InEditor */
    explicit SOutlinerPanel(class MEditor& InEditor);

    /** Registers the panel, the Scenes panel and the rename command */
    void Start();

    /** Removes them */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

    /** Draws the Scenes panel: the project's scenes */
    void DrawScenes();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<struct FMenuItem>& Items);

    /** Draws the row of an entity, Depth steps in */
    void DrawEntityRow(const FOutlinerEntityView& Row, int32 Depth);

    /** Draws the row of a folder */
    void DrawFolderRow(const FOutlinerFolderView& Folder);

    /** Draws the field that renames Entity in place */
    void DrawRenameField(FEntity Entity);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The Outliner's state, which only the FOutliner library reads and writes */
    FOutlinerData Data;

    /** What was right-clicked, and the menu to open in this frame, until it opens */
    FEntity ContextEntity;
    FString ContextFolder;
    FStringView OpenMenu;
};
