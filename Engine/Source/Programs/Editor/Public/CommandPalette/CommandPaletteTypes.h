#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// What a row of the palette stands for
enum class EPaletteKind : uint8
{
    Asset,   // Id: the asset's id; opens it
    Command, // Id: the command's id; runs it
    Setting, // Id: the setting's name; shows it in Settings
    Section, // Id: the name of a section of Settings; shows it
    Panel,   // Id: the panel's id; shows it
    Entity,  // Id: the entity's reference; selects and frames it
    Line,    // Id: the typed line; runs it
    Text,    // Id: text that takes the place of the typed line
};

// One row of the palette
struct FPaletteItem final
{
    /** What it stands for */
    EPaletteKind Kind = EPaletteKind::Command;

    /** What choosing it uses, as EPaletteKind says */
    FString Id;

    /** Its name */
    FString Name;

    /** Where it is, in small text after the name */
    FString Context;

    /** Its keys */
    FString Key;

    /** A line about it, for its tooltip */
    FString Tip;

    /** Why it cannot be chosen now, or empty */
    FString Reason;

    /** The label over the group that it is the first of, or empty */
    FString Head;

    /** Its icon */
    EUIIcon Icon = EUIIcon::None;

    /** Its icon's color */
    FColor IconColor;

    /** The letters of the name that the search matches */
    TArray<int32> Lit;

    /** True for a document with unsaved changes */
    bool bUnsaved = false;

    /** Its place among the matches, lower first */
    int32 Rank = 0;
};
