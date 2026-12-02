#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"
#include "Common/CommonTypes.h"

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

