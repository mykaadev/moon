#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"
#include "World/Debug/Types/DebugTypes.h"

// The viewport's menus and the view modes and shown things they switch
class LViewportMenusLibrary final
{
public: // Functions
    LViewportMenusLibrary() = delete;

    /** Reads the shown things into Data when their setting's text changed */
    static void ReadShown(FViewportData& Data, class MEditor& Editor);

    /** The view mode every view draws, such as "lit" or "wireframe"; empty without debug drawing */
    [[nodiscard]] static FStringView GetMode(class MEditor& Editor);

    /** Switches every view to the view mode named Mode; false when there is no mode of that name */
    static bool SetMode(class MEditor& Editor, FStringView Mode);

    /** The name for people of the view mode that every view draws; empty without debug drawing */
    [[nodiscard]] static FString GetModeLabel(class MEditor& Editor);

    /** True while any collision category of Debug shows */
    [[nodiscard]] static bool IsCollisionShown(const class SDebugDrawSubsystem* Debug);

    /** Shows every collision category of Debug, 2D and 3D, or hides them all while any shows */
    static void ToggleCollision(class SDebugDrawSubsystem* Debug);

    /** The menu of the editor's modes: Select, then those that modules added */
    [[nodiscard]] static TArray<FMenuItem> BuildEditorModeMenu(class MEditor& Editor);

    /** The layout menu: one, two or four panes */
    [[nodiscard]] static TArray<FMenuItem> BuildLayoutMenu(const FViewportData& Data, class MEditor& Editor);

    /** Adds to Items the view modes, of which one is on: those with a menu order, then the rest in a fold */
    static void AddModeItems(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** The Show menu: the view modes, the viewport's own things, then the debug drawing by group */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FViewportData& Data, class MEditor& Editor);

    /** Adds to Items a fold for each group of debug drawing, without the view modes */
    static void AddDebugItems(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** The right-click menu: the selection's when an entity was hit, else Place Here */
    [[nodiscard]] static TArray<FMenuItem> BuildContextMenu(const FViewportData& Data, class MEditor& Editor);

    /** The view menu: Perspective, the 2D plane, camera speed, a camera from the view and bookmarks */
    [[nodiscard]] static TArray<FMenuItem> BuildViewMenu(const FViewportData& Data, class MEditor& Editor);

    /** Runs what was chosen in one of the viewport's menus; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunMenuItem(FViewportData& Data, class MEditor& Editor, const FMenuItem& Item);

private:
    /** Adds the Place Here submenu, which places entities, lights and prefabs at At */
    static void AddPlaceItems(TArray<FMenuItem>& Items, class MEditor& Editor, const FString& At);

    /** Adds the selection's menu items, such as Edit, Frame, Duplicate, Delete and Snap to Floor */
    static void AddSelectionItems(TArray<FMenuItem>& Items, class MEditor& Editor, FEntity Selected);

    /** The view modes of Debug with a bar order, by it, or those without one */
    [[nodiscard]] static TArray<const FDebugCategory*> GetModes(const class SDebugDrawSubsystem& Debug, bool bCommon);

    /** Saves the shown things in the user's settings */
    static void SaveShown(const FViewportData& Data, class MEditor& Editor);
};
