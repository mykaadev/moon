#pragma once

#include "Core/CoreMinimal.h"

// The languages of the texts for players: text.Language and text.SourceLanguage
struct FTextSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "text";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Localization";

    /** The code of the language that players see; empty for the language of the system, or SourceLanguage in automated runs */
    MPROPERTY(Setting, Tooltip("The language that players see, such as fr or pt-BR. Empty is the language of the system, and automated runs take the source language. test is made from the source texts and shows what is not translated"))
    FString Language;

    /** The code of the language that the project's texts are written in */
    MPROPERTY(Setting, Tooltip("The language that the texts of the project are written in, such as en"))
    FString SourceLanguage = "en";
};
