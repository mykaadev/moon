#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A language that the game has
struct FLanguageInfo final
{
    /** Its code, such as "pt-BR", which text.Language takes */
    FString Code;

    /** Its name in its own words, such as "Português (Brasil)"; its code when no file gives a name */
    FString Name;

    /** Its file; invalid for the source language when it has none */
    FAssetId Asset;
};
