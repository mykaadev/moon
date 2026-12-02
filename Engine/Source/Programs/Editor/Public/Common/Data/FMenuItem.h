#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"

// What an entry of a menu is
enum class EMenuItemKind : uint8
{
    Command,      // Runs CommandId with Arguments
    Lines,        // Runs each of Lines as one undo step titled Label
    Action,       // Something of the tool that built the menu, by Action and Value; its library runs it
    Unavailable,  // Shows Label greyed out, with the reason as its tooltip
    Header,       // A faint line saying what the menu is about, with a separator under it
    Section,      // A section's label
    Separator,    // A line between groups
    SubmenuBegin, // Opens a submenu named Label; the items up to its SubmenuEnd are in it
    SubmenuEnd,   // Ends the submenu
    Field,        // A text field with Value, and Label as its hint; typing changes it, as an Action with the new text
    Note,         // A small faint line of text
};

// One entry of a menu, as a tool's library builds it and a menu list draws it
struct FMenuItem final
{
    /** What it is */
    EMenuItemKind Kind = EMenuItemKind::Command;

    /** What it says, its keys, and its tooltip */
    FString Label{};
    FString Shortcut{};
    FString Tooltip{};

    /** Its tone, false when it cannot be chosen now, and true when it shows a check */
    EUITone Tone = EUITone::Normal;
    bool bEnabled = true;
    bool bChecked = false;

    /** For a command: its id and arguments; for lines: the command lines */
    FString CommandId{};
    MCommandArguments Arguments{};
    TArray<FString> Lines{};

    /** For an action or a field: which, in the numbers of the tool that built the menu, and its text */
    int32 Action = 0;
    FString Value{};

    /** For a field: true when the same line goes on with the next item, such as a button beside it */
    bool bSameLine = false;
};

// What a menu list reports: the chosen item, and for a field the text typed
struct FMenuChoice final
{
    /** The index of the chosen or typed-in item, or IndexNone */
    int32 Index = IndexNone;

    /** For a field: the text it holds now */
    FString Value{};

    /** True when an item was chosen or typed in */
    [[nodiscard]] bool IsSet() const { return Index != IndexNone; }
};
