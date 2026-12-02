#include "Audio/MSound.h"

#include "FileSystem/Library/FFileSystem.h"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <cstring>

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

TResult<TUniquePtr<MSound>> MSound::Load(FStringView Path)
{
    if (FString(Path).EndsWith(".ogg") || FString(Path).EndsWith(".OGG"))
    {
        return LoadOgg(Path);
    }
    SDL_AudioSpec Spec{};
    Uint8* Samples = nullptr;
    Uint32 ByteCount = 0;
    if (!SDL_LoadWAV(FString(Path).GetCStr(), &Spec, &Samples, &ByteCount))
    {
        return MakeError("The sound '{}' cannot be read: {}", Path, SDL_GetError());
    }
    return TUniquePtr<MSound>(new MSound(Samples, ByteCount, static_cast<int32>(Spec.format), Spec.channels, Spec.freq));
}

TResult<TUniquePtr<MSound>> MSound::LoadOgg(FStringView Path)
{
    // The whole file decodes at once into 16-bit samples, which SDL's memory then keeps
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(Path);
    if (Bytes.IsError())
    {
        return Bytes.GetError();
    }
    int Channels = 0;
    int SampleRate = 0;
    short* Decoded = nullptr;
    const int Frames = stb_vorbis_decode_memory(Bytes->GetData(), Bytes->Num(), &Channels, &SampleRate, &Decoded);
    if (Frames <= 0 || Decoded == nullptr)
    {
        std::free(Decoded);
        return MakeError("The sound '{}' cannot be read: it is not an Ogg Vorbis file, or it is damaged.", Path);
    }
    const uint32 ByteCount = static_cast<uint32>(Frames) * static_cast<uint32>(Channels) * sizeof(short);
    uint8* const Samples = static_cast<uint8*>(SDL_malloc(ByteCount));
    if (Samples == nullptr)
    {
        std::free(Decoded);
        return MakeError("The sound '{}' needs more memory than there is.", Path);
    }
    std::memcpy(Samples, Decoded, ByteCount);
    std::free(Decoded);
    return TUniquePtr<MSound>(new MSound(Samples, ByteCount, static_cast<int32>(SDL_AUDIO_S16), Channels, SampleRate));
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
