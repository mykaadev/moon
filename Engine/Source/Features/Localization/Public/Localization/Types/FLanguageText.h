#pragma once

#include "Core/CoreMinimal.h"

// One text of a language file
struct FLanguageText final
{
    /** What FText::GetId gives: the key, or the category and a hash of the words for a text without one */
    FString Id;

    /** The words in the source language that the translation was made from. When the game has others now, players see those; empty fits all */
    MPROPERTY()
    FString Source;

    /** The translation; empty while there is none. The game does not read it from the file of the source language */
    MPROPERTY()
    FString Text;

    /** One place where the text stands, such as "Hud: CoinsText" for a widget of the screen Hud, to find it again after its words changed; never the id of an asset */
    MPROPERTY()
    FString Place;

    /** What a translator must know; the file of the source language holds it for every language */
    MPROPERTY()
    FString Note;
};
