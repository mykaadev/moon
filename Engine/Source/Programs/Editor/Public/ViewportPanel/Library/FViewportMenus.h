#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's menus, and the view modes and shown things they switch: the layout, Show,
// right-click and view menus
//
//     const TArray<FMenuItem> Items = FViewportMenus::BuildShowMenu(Data, Editor);
//     (void)FViewportMenus::RunMenuItem(Data, Editor, Items[Chosen], Choice);
class FViewportMenus final
{
public: // Functions
    FViewportMenus() = delete;

    /** Registers the setting that keeps the shown things between runs, and reads them into Data */
    static void LoadShown(FViewportData& Data, class MEditor& Editor);

    /** The view mode that every view draws, game and editor alike, such as "lit" or "wireframe"; empty without debug drawing */
    [[nodiscard]] static FStringView GetMode(class MEditor& Editor);

    /** Switches every view to the view mode named Mode; false when there is no mode of that name */
    static bool SetMode(class MEditor& Editor, FStringView Mode);

    /** The view modes the bar offers: lit, unlit, wireframe, lighting and complexity, those that exist, in that order */
    [[nodiscard]] static TArray<const FDebugCategory*> GetBarModes(class MEditor& Editor);

    /** True while the still colliders or the moving bodies show */
    [[nodiscard]] static bool IsCollisionShown(class MEditor& Editor);

    /** Shows or hides the colliders of still and moving bodies, and the triggers */
    static void ToggleCollision(class MEditor& Editor);

    /** The layout menu: one, two or four panes */
    [[nodiscard]] static TArray<FMenuItem> BuildLayoutMenu(const FViewportData& Data, class MEditor& Editor);

    /** The Show menu: the viewport's own things, then the view modes and the debug drawing, by group */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FViewportData& Data, class MEditor& Editor);

    /** Adds to Items the view modes, then the debug drawing by group, which every view shares and RunMenuItem runs */
    static void AddDebugItems(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** The right-click menu: placing at the spot, the selection's transform, folders and the view */
    [[nodiscard]] static TArray<FMenuItem> BuildContextMenu(const FViewportData& Data, class MEditor& Editor);

    /** The view menu of the navigation gizmo */
    [[nodiscard]] static TArray<FMenuItem> BuildViewMenu(const FViewportData& Data, class MEditor& Editor);

    /** Runs what was chosen in one of the viewport's menus */
    [[nodiscard]] static FRunResult RunMenuItem(
        FViewportData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

private:
    /** Adds the Place Here submenu, which places entities, lights and prefabs at At */
    static void AddPlaceItems(TArray<FMenuItem>& Items, class MEditor& Editor, const FString& At);

    /** Adds Align to Grid and Reset Rotation for Selected */
    static void AddTransformItems(TArray<FMenuItem>& Items, class MEditor& Editor, MEntity Selected);

    /** Adds Group into Folder and Make Prefab from Selection */
    static void AddFolderItems(TArray<FMenuItem>& Items, const FViewportData& Data, class MEditor& Editor, MEntity Selected);

    /** Adds focus, piloting, camera from view and the bookmarks */
    static void AddViewItems(TArray<FMenuItem>& Items, const FViewportData& Data, class MEditor& Editor, MEntity Selected);

    /** Saves the shown things in the user's settings */
    static void SaveShown(const FViewportData& Data, class MEditor& Editor);
};
