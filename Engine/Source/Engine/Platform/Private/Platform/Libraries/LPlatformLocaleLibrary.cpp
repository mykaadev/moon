#include "Platform/Libraries/LPlatformLocaleLibrary.h"

#include <SDL3/SDL.h>

TArray<FString> LPlatformLocaleLibrary::GetPreferredLanguages()
{
    TArray<FString> Languages;
    int Count = 0;
    SDL_Locale** const Locales = SDL_GetPreferredLocales(&Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const SDL_Locale& Locale = *Locales[Index];
        Languages.AddUnique(Locale.country != nullptr ? FString::Format("{}-{}", Locale.language, Locale.country) : FString(Locale.language));
    }
    SDL_free(Locales);
    return Languages;
}
