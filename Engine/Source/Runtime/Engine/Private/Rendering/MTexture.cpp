#include "Rendering/MTexture.h"

#include <SDL3/SDL.h>

MTexture::MTexture(SDL_Texture& InSdlTexture, FVector2 InSize)
    : SdlTexture(&InSdlTexture), Size(InSize)
{
}

MTexture::~MTexture()
{
    SDL_DestroyTexture(SdlTexture);
}
