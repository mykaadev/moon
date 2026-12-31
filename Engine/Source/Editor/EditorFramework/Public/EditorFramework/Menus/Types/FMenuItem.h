#pragma once

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Menus/Types/MenusTypes.h"
#include "UI/Types/FUIStyle.h"

// One entry of a menu: a command, an action, a field, a header or a separator
struct FMenuItem final
{
    /** A command without a label yet */
    FMenuItem() = default;

    /** An entry of InType that says InLabel */
    explicit FMenuItem(EMenuItemType InType, FStringView InLabel = {})
        : Type(InType)
        , Label(InLabel)
    {
    }

    /** What it is */
    EMenuItemType Type = EMenuItemType::Command;

    /** What it says */
    FString Label;

    /** Its keys, shown at the right */
    FString Shortcut;

    /** A small tag after the label, such as plugin on an item that a module added; empty for none */
    FString Badge;

    /** The picture before its label; none for most items */
    FUIIcon Icon = EUIIcon::None;

    /** Its tooltip; empty for none */
    FString Tooltip;

    /** Its tone */
    EUITone Tone = EUITone::Normal;

    /** False when it cannot be chosen now */
    bool bEnabled = true;

    /** True when it is on, which its mark shows */
    bool bChecked = false;

    /** What choosing it does to the menu */
    EMenuItemPick Pick = EMenuItemPick::Closes;

    /** For a command: its id */
    FString CommandId;

    /** For a command: its arguments */
    FCommandArguments Arguments;

    /** For lines: the command lines */
    TArray<FString> Lines;

    /** For an action or a field: which, in the numbers of the tool that built the menu */
    int32 Action = 0;

    /** For a field: its text; for a fold: a short text at its right, such as "2 on"; for an action: the value it acts on, such as a folder or a path */
    FString Value;

    /** For a field: true when the same line goes on with the next item, such as a button beside it */
    bool bSameLine = false;
};
