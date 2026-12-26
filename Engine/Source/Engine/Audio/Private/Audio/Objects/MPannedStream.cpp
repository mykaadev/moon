#include "Audio/Objects/MPannedStream.h"

#include "Audio/Libraries/LAudioSpaceLibrary.h"

TUniquePtr<MPannedStream> MPannedStream::Create(SDL_AudioStream& Source, const SDL_AudioSpec& Output)
{
    // The source converts to the device's rate, so what is taken here plays at once and nothing waits with an old side
    SDL_AudioSpec Stereo;
    Stereo.format = SDL_AUDIO_F32;
    Stereo.channels = 2;
    Stereo.freq = Output.freq;
    TUniquePtr<MPannedStream> Panned(new MPannedStream(Source));
    Panned->Stream = SDL_CreateAudioStream(&Stereo, &Output);
    if (Panned->Stream == nullptr || !SDL_SetAudioStreamFormat(&Source, nullptr, &Stereo)
        || !SDL_SetAudioStreamGetCallback(Panned->Stream, &TakeSamples, Panned.Get()))
    {
        return nullptr;
    }
    return Panned;
}

MPannedStream::~MPannedStream()
{
    SDL_DestroyAudioStream(Stream);
}

void MPannedStream::TakeSamples(void* Self, SDL_AudioStream* Target, int ByteCount, int)
{
    const MPannedStream& Panned = *static_cast<const MPannedStream*>(Self);
    float Left = 1.0f;
    float Right = 1.0f;
    LAudioSpaceLibrary::GetSpeakerGains(Panned.Pan, Left, Right);

    // Through a small buffer, as the audio thread must not wait for memory
    static constexpr int32 MaxFrames = 512;
    float Samples[MaxFrames * 2];
    int32 Missing = ByteCount;
    while (Missing > 0)
    {
        const int32 Taken = SDL_GetAudioStreamData(&Panned.Source, Samples, LMathLibrary::Min(Missing, static_cast<int32>(sizeof(Samples))));
        if (Taken <= 0)
        {
            return;
        }
        const int32 Frames = Taken / static_cast<int32>(sizeof(float) * 2);
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Samples[Frame * 2] *= Left;
            Samples[Frame * 2 + 1] *= Right;
        }
        SDL_PutAudioStreamData(Target, Samples, Taken);
        Missing -= Taken;
    }
}
