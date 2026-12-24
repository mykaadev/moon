#pragma once

#include "CoreMinimal.h"
#include "Translations/Data/FTranslationChange.h"

// Changes of translations that Ctrl Z takes back together
struct FTranslationStep final
{
    /** What people read after Undo, such as "Translate 'Play'" */
    FString Label;

    /** The changes, each of another entry of the same file */
    TArray<FTranslationChange> Changes;
};
