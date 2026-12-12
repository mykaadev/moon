#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// What an entry of a menu is
enum class EMenuItemType : uint8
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

// What running an editor action gave, for a notice; an empty message shows nothing
struct FRunResult final
{
    /** The notice's text */
    FString Message{};

    /** The notice's type: Warning when the action failed */
    EUINotify Type = EUINotify::Info;
};
