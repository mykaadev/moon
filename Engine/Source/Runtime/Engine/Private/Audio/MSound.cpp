#include "Audio/MSound.h"

#include <SDL3/SDL.h>

TResult<TUniquePtr<MSound>> MSound::Load(FStringView Path)
{
    SDL_AudioSpec Spec{};
    Uint8* Samples = nullptr;
    Uint32 ByteCount = 0;
    if (!SDL_LoadWAV(FString(Path).GetCStr(), &Spec, &Samples, &ByteCount))
    {
        return MakeError("The sound '{}' cannot be read: {}", Path, SDL_GetError());
    }
    return TUniquePtr<MSound>(new MSound(Samples, ByteCount, static_cast<int32>(Spec.format), Spec.channels, Spec.freq));
}

MSound::MSound(uint8* InSamples, uint32 InByteCount, int32 InFormatCode, int32 InChannels, int32 InSampleRate)
    : Samples(InSamples), ByteCount(InByteCount), FormatCode(InFormatCode), Channels(InChannels), SampleRate(InSampleRate)
{
    const int32 FrameBytes = static_cast<int32>(SDL_AUDIO_BYTESIZE(static_cast<SDL_AudioFormat>(FormatCode))) * Channels;
    Duration = FrameBytes > 0 && SampleRate > 0 ? static_cast<float>(ByteCount) / static_cast<float>(FrameBytes * SampleRate) : 0.0f;
}

MSound::~MSound()
{
    SDL_free(Samples);
}
