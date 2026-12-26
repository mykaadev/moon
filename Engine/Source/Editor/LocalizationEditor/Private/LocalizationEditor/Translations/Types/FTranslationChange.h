#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguageText.h"

// One entry of a language file before and after a change
struct FTranslationChange final
{
    /** The language file */
    FAssetId File;

    /** The id of the text */
    FString Id;

    /** The entry before; unset when there was none */
    TOptional<FLanguageText> Before;

    /** The entry after; unset when it went away */
    TOptional<FLanguageText> After;
};
