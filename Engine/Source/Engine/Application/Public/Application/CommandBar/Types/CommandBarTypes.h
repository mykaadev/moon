#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// One row of the command bar
struct FCommandBarItem final
{
    /** What it stands for, which its source reads, such as "Command" or "Asset" */
    FName Kind;

    /** What choosing it uses, as its kind says */
    FString Id;

    /** Its name */
    FString Name;

    /** Where it is, in small text after the name */
    FString Context;

    /** Its keys */
    FString Key;

    /** The line Tab writes for it, or empty to go by its kind */
    FString Fill;

    /** A line about it, for its tooltip */
    FString Tip;

    /** Why it cannot be chosen now, or empty */
    FString Reason;

    /** The label over the group that it is the first of, or empty */
    FString Head;

    /** Its icon */
    FUIIcon Icon = EUIIcon::None;

    /** Its icon's color */
    FColor IconColor;

    /** The letters of the name that the search matches */
    TArray<int32> Lit;

    /** True for a document with unsaved changes */
    bool bUnsaved = false;

    /** Its place among the matches, lower first */
    int32 Rank = 0;
};

// The kinds of rows the command bar itself runs
struct FCommandBarKinds final
{
    /** Id: a command's id; runs it */
    static constexpr FName Command = FName("Command");

    /** Id: a typed line; runs it */
    static constexpr FName Line = FName("Line");

    /** Id: text that takes the place of the typed line */
    static constexpr FName Text = FName("Text");
};
