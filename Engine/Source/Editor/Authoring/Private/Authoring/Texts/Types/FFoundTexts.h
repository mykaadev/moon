#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"

// A text for players in one place
struct FFoundText final
{
    /** Its key; empty for a property or a widget */
    FString Key;

    /** Its category */
    FString Category;

    /** Its words in the source language */
    FString Source;

    /** Where it stands */
    FTextPlace Place;
};

// What one file gives to the texts of a project. Its places lack the asset, the owner and the file, which can change while it stays the same
struct FFoundTexts final
{
    /** The texts, in the order of the file */
    TArray<FFoundText> Texts;

    /** What is wrong */
    TArray<FTextProblem> Problems;

    /** The words of types that no module has now */
    TArray<FUnknownText> Unknown;
};
