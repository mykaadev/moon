#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Menus/Data/FMenuItem.h"
#include "Menus/Library/FMenus.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's menus, and the view modes and shown things they switch: the layout, Show,
// right-click and view menus
//
//     const TArray<FMenuItem> Items = FViewportMenus::BuildShowMenu(Data, Editor);
//     (void)FViewportMenus::RunMenuItem(Data, Editor, Items[Chosen]);
class FViewportMenus final
{
public: // Functions
    FViewportMenus() = delete;

    /** Registers the setting that keeps the shown things between runs, and reads them into Data */
    static void LoadShown(FViewportData& Data, class MEditor& Editor);

    /** Reads the shown things into Data when their setting's text changed, so a change made from the console shows at once */
    static void ReadShown(FViewportData& Data);

    /** The view mode that every view draws, game and editor alike, such as "lit" or "wireframe"; empty without debug drawing */
    [[nodiscard]] static FStringView GetMode(class MEditor& Editor);

    /** Switches every view to the view mode named Mode; false when there is no mode of that name */
    static bool SetMode(class MEditor& Editor, FStringView Mode);

    /** The view modes Debug puts on the bar, by their bar order; none without debug drawing */
    [[nodiscard]] static TArray<const FDebugCategory*> GetBarModes(const class MDebugDraw* Debug);

    /** True while any collision category of Debug shows */
    [[nodiscard]] static bool IsCollisionShown(const class MDebugDraw* Debug);

    /** Shows every collision category of Debug, 2D and 3D, or hides them all while any shows */
    static void ToggleCollision(class MDebugDraw* Debug);

    /** The layout menu: one, two or four panes */
    [[nodiscard]] static TArray<FMenuItem> BuildLayoutMenu(const FViewportData& Data, class MEditor& Editor);

    /** The Show menu: the viewport's own things, then the view modes and the debug drawing, by group */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FViewportData& Data, class MEditor& Editor);

    /** Adds to Items the view modes, then the debug drawing by group, which every view shares and RunMenuItem runs */
    static void AddDebugItems(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** The right-click menu: the selection's when an entity was hit, otherwise Place Here and Paste at the spot */
    [[nodiscard]] static TArray<FMenuItem> BuildContextMenu(const FViewportData& Data, class MEditor& Editor);

    /** The view menu: Perspective and the 2D plane, then the camera's speed, a camera from the view and the bookmarks */
    [[nodiscard]] static TArray<FMenuItem> BuildViewMenu(const FViewportData& Data, class MEditor& Editor);

    /** Runs what was chosen in one of the viewport's menus; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunMenuItem(FViewportData& Data, class MEditor& Editor, const FMenuItem& Item);

private:
    /** Adds the Place Here submenu, which places entities, lights and prefabs at At */
    static void AddPlaceItems(TArray<FMenuItem>& Items, class MEditor& Editor, const FString& At);

    /** Adds Edit on an instance, Frame, Pilot on a camera, Duplicate, Copy, Paste, Delete, Snap to Floor, and Unpack or Make Prefab for Selected */
    static void AddSelectionItems(TArray<FMenuItem>& Items, class MEditor& Editor, MEntity Selected);

    /** Saves the shown things in the user's settings */
    static void SaveShown(const FViewportData& Data, class MEditor& Editor);
};
