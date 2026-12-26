#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguageText.h"

// How the translations of one language fit the texts of a project
struct FLanguageStatus final
{
    /** The translation of each of FProjectTexts::Texts, in their order */
    TArray<FTextStatus> Texts;

    /** The whole project, then each category in the order of a tree */
    TArray<FTextCoverage> Coverage;

    /** The translations and notes that nothing uses any more */
    TArray<FLanguageText> Unused;

    /** Those that a file that cannot be read may use, or a type that no module has now */
    TArray<FLanguageText> Unsure;
};
