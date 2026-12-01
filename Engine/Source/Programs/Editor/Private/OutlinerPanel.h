#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// The Outliner panel (Scene.Outliner), as the Main board draws it: a Filter menu (show only
// unsaved entities, entities with problems or prefab instances; types; folders and the Id
// column), a search by name, type or id, and + to add an entity; chips for the filters on;
// then a table with the visibility in the viewport, the label with its folder or parent
// tree, the type and the id. A dot marks an unsaved entity and a sign an entity with a
// problem. The foot counts what shows, what is unsaved and what is selected. A right-click
// opens a menu of commands for an entity, a folder or the empty space; F2 renames the selected
// entity in place. Beside it, the Scenes panel lists the project's scenes
//
// Owner of:   the search, the filters, what is folded, the right-clicked row, the name being typed
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, its scene and problems, the UI layer
// Saved:      nothing
class SOutlinerPanel final
{
public: // Functions
    /** The Outliner of InEditor */
    explicit SOutlinerPanel(class MEditor& InEditor);

    /** Registers the panel and the Scenes panel */
    void Start();

    /** Removes them */
    void Stop();

private: // Types
    /** An entity of the list */
    struct FRow
    {
        /** The entity */
        FEntity Entity;

        /** Its parent, or an invalid handle */
        FEntity Parent;

        /** Its kind for people: Prefab, Camera, Sprite or Entity */
        FStringView Kind;

        /** True when it passes the search and the filters */
        bool bMatches = true;
    };

private:
    /** Draws the panel */
    void Draw();

    /** Draws the Scenes panel: the project's scenes */
    void DrawScenes();

    /** Draws the Filter menu's content */
    void DrawFilterMenu(const TArray<FRow>& Rows);

    /** Draws the right-click menu of an entity */
    void DrawEntityMenu(FEntity Entity);

    /** Draws the right-click menu of a folder */
    void DrawFolderMenu(FStringView Folder);

    /** Draws the right-click menu of the empty space */
    void DrawEmptyMenu();

    /** Draws the Move to Folder submenu for Entity */
    void DrawMoveMenu(FEntity Entity);

    /** Starts renaming the selected entity in place */
    void StartRename();

    /** Draws the field that renames Entity in place, and renames it when the field is done */
    void DrawRenameField(FEntity Entity);

    /** Draws the row of Row, Depth steps in, then its children */
    void DrawEntityRow(const FRow& Row, const TArray<FRow>& Rows, int32 Depth, int32& Index);

    /** Draws the row of the folder Folder */
    void DrawFolderRow(FStringView Folder, int32 Count, int32& Index);

    /** True when Row or one of its children passes the search and the filters */
    [[nodiscard]] static bool IsNeeded(const FRow& Row, const TArray<FRow>& Rows);

    /** The kind of Entity for people: Prefab for an instance's root, then Camera, Sprite or Entity */
    [[nodiscard]] static FStringView GetKind(FEntity Entity);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The entities' rows in the order this frame draws them, and the order of the last frame, for a Shift click that selects a range */
    TArray<FEntity> DrawnRows;
    TArray<FEntity> LastDrawnRows;

    /** The search */
    FString Search;

    /** Show only the unsaved entities */
    bool bOnlyUnsaved = false;

    /** Show only the entities with problems */
    bool bOnlyProblems = false;

    /** Show only the entities of prefab instances */
    bool bOnlyPrefabs = false;

    /** The kinds not shown */
    TArray<FString> HiddenKinds;

    /** Group the roots by folder */
    bool bShowFolders = true;

    /** Show the Id column */
    bool bShowIds = true;

    /** The numbers of the folded entities, and the names of the folded folders */
    TArray<uint32> FoldedEntities;
    TArray<FString> FoldedFolders;

    /** True to sort the labels from Z to A */
    bool bDescending = false;

    /** What was right-clicked, until its menu opens: an entity, a folder, or the empty space */
    FEntity ContextEntity;
    FString ContextFolder;
    bool bOpenEntityMenu = false;
    bool bOpenFolderMenu = false;
    bool bOpenEmptyMenu = false;

    /** The entity being renamed in place, its name being typed, and whether the field takes the keyboard next */
    FEntity Renaming;
    FString RenameDraft;
    bool bRenameFocus = false;

    /** The new folder name typed in the Move to Folder menu */
    FString NewFolder;
};
