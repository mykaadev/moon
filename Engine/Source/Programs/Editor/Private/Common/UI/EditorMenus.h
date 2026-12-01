#pragma once

#include "Commands.h"
#include "CoreMinimal.h"
#include "UI/UIStyle.h"

// Builds right-click menus from commands, as the ContextMenus board asks. Every item runs a
// command, so its label, its shortcut and whether it can run match the palette, the menus and
// the console. An item that cannot run stays visible, greyed, and says why when hovered. Main
// actions come first, then editing, creating and viewing, and destructive actions last, in red
//
//     SEditorMenus::Header("Ship · Sprite");
//     SEditorMenus::Command(Editor, "entity.duplicate", FCommandArguments().Set("entity", "Ship"));
//     SEditorMenus::Unavailable("Make Prefab", "Prefabs are not built yet");
class SEditorMenus final
{
public: // Functions
    SEditorMenus() = delete;

    /** Draws what the menu is about, as its first line */
    static void Header(FStringView Text);

    /** Draws the command Id as an item, named Label or the command's title, with its shortcut; runs it with Arguments when chosen. Tone colors the label, such as Error for a delete. True when it ran and worked */
    static bool Command(class MEditor& Editor, FStringView Id, const FCommandArguments& Arguments = {}, FStringView Label = {}, EUITone Tone = EUITone::Normal);

    /** Draws the command Id as an item that runs Lines, several commands, in one undoable transaction titled with the item's label. True when every line worked */
    static bool Commands(class MEditor& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines);

    /** Draws an item that the editor cannot do yet, greyed, with Why when hovered */
    static void Unavailable(FStringView Label, FStringView Why, FStringView Shortcut = {});

    /** Draws the project's prefabs as items that place one with prefab.place and the inputs Where, such as --parent=Rock or --location=[0, 0, 0] */
    static void PrefabList(class MEditor& Editor, FStringView Where);
};
