#pragma once

#include "Core/CoreMinimal.h"

// The words of a text in the language of the player, with its placeholders still in them
struct FTranslation final
{
    /** The words, such as "{Count} {Count|one:pièce|other:pièces}" */
    FString Words;

    /** The code of the language that the words are in, whose plural rules they follow */
    FString Language;
};
