#pragma once

#include "Common/Data/MenuItem.h"
#include "CoreMinimal.h"
#include "UI/UIContext.h"

// Builds the menu items that the editor's tools share, and runs the ones that run commands. A
// tool's library builds its menus as lists of FMenuItem; its panel draws them with SMenuList and
// hands the choice back to the library, which runs it here or, for its own actions, itself
//
// Owner of:   nothing
// Writes:     the edit world, through the commands the items run
// Reads:      the editor's commands, assets and selection
// Events:     none
// Uses:       the editor, its commands and transactions
// Saved:      nothing
class FMenus final
{
public: // Types
    /** What running an item gave, for a notification; an empty message shows nothing */
    struct FRunResult
    {
        FString Message;
        EUINotify Kind = EUINotify::Info;
    };

public: // Functions
    FMenus() = delete;

    /** An item that runs the command Id with Arguments, named Label or the command's title; it can be chosen when the command can run */
    [[nodiscard]] static FMenuItem Command(class MEditor& Editor, FStringView Id, const FCommandArguments& Arguments = {}, FStringView Label = {}, EUITone Tone = EUITone::Normal);

    /** An item that runs Lines as one undo step titled Label, when the command Id can run */
    [[nodiscard]] static FMenuItem Lines(class MEditor& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines);

    /** An item of the tool that builds the menu: Action and Value say which, and its library runs it */
    [[nodiscard]] static FMenuItem Action(FStringView Label, int32 Action, bool bChecked = false, bool bEnabled = true, FStringView Value = {});

    /** An item that cannot be chosen, with Why as its tooltip */
    [[nodiscard]] static FMenuItem Unavailable(FStringView Label, FStringView Why, FStringView Shortcut = {});

    /** A header, a section label, a separator, a note */
    [[nodiscard]] static FMenuItem Header(FStringView Text);
    [[nodiscard]] static FMenuItem Section(FStringView Text);
    [[nodiscard]] static FMenuItem Separator();
    [[nodiscard]] static FMenuItem Note(FStringView Text);

    /** The start and the end of a submenu named Label */
    [[nodiscard]] static FMenuItem SubmenuBegin(FStringView Label, bool bEnabled = true);
    [[nodiscard]] static FMenuItem SubmenuEnd();

    /** A text field holding Value, with Hint, that reports typing as Action */
    [[nodiscard]] static FMenuItem Field(FStringView Hint, FStringView Value, int32 Action, bool bSameLine = false);

    /** The project's prefabs, each an item that places it with Where, such as --parent=Rock, as one undo step */
    static void AddPrefabs(TArray<FMenuItem>& Items, class MEditor& Editor, FStringView Where);

    /** Paste, or Paste as Child with Parent: an item when the clipboard holds entities, otherwise one that says it does not */
    [[nodiscard]] static FMenuItem Paste(class MEditor& Editor, FStringView Label, FStringView Parent = {});

    /** Runs Item when it is a command or lines; nothing for the other kinds */
    [[nodiscard]] static FRunResult Run(class MEditor& Editor, const FMenuItem& Item);
};
