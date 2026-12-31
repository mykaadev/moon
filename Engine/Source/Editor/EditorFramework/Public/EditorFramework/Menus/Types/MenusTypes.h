#pragma once

#include "Core/CoreMinimal.h"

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
    FoldBegin,    // A row named Label that shows or hides the items up to its FoldEnd, in the same menu
    FoldEnd,      // Ends the fold
    Field,        // A text field with Value, and Label as its hint; typing changes it, as an Action with the new text
    Note,         // A small faint line of text
};

// What a click on an entry of a menu does to the menu, which its mark tells
enum class EMenuItemPick : uint8
{
    Closes, // Closes the menu; a check when it is on
    Switch, // Switches the entry on or off and keeps the menu open; a box, as several can be on
    Choice, // Chooses one among several and keeps the menu open; a circle, as only one is on
};

// What a menu list reports: the chosen item, and for a field the text typed
struct FMenuChoice final
{
    /** The index of the chosen or typed-in item, or IndexNone */
    int32 Index = IndexNone;

    /** For a field: the text it holds now */
    FString Value;

    /** True when an item was chosen or typed in */
    [[nodiscard]] bool IsSet() const { return Index != IndexNone; }
};
