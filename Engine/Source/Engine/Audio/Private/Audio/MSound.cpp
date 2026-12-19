#include "Audio/MSound.h"

#include "Assets/Library/FAssetFile.h"
#include "Misc/Library/FMemory.h"

#include <SDL3/SDL.h>

#include <cstdlib>

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

// How long the moment is that GetLevel listens to, in seconds
static constexpr float LevelSeconds = 0.03f;

TResult<TUniquePtr<MSound>> MSound::Load(FStringView Path)
{
    // An asset file holds the sound's file; an Ogg file starts with OggS
    const TResult<TArray<uint8>> Bytes = FAssetFile::ReadBytes(Path);
    ENGINE_RETURN_IF_ERROR(Bytes);
    if (Bytes->Num() >= 4 && FStringView(reinterpret_cast<const char*>(Bytes->GetData()), 4) == "OggS")
    {
        return LoadOgg(Bytes.GetValue(), Path);
    }
    SDL_AudioSpec Spec;
    Uint8* Samples = nullptr;
    Uint32 ByteCount = 0;
    SDL_IOStream* const Stream = SDL_IOFromConstMem(Bytes->GetData(), static_cast<size_t>(Bytes->Num()));
    if (Stream == nullptr || !SDL_LoadWAV_IO(Stream, true, &Spec, &Samples, &ByteCount))
    {
        return MakeError("The sound '{}' cannot be read: {}", Path, SDL_GetError());
    }
    return TUniquePtr<MSound>(new MSound(Samples, ByteCount, static_cast<int32>(Spec.format), Spec.channels, Spec.freq));
}

TResult<TUniquePtr<MSound>> MSound::LoadOgg(TArrayView<const uint8> Bytes, FStringView Path)
{
    // The whole file decodes at once into 16-bit samples, which SDL's memory then keeps
    int Channels = 0;
    int SampleRate = 0;
    short* Decoded = nullptr;
    const int Frames = stb_vorbis_decode_memory(Bytes.GetData(), Bytes.Num(), &Channels, &SampleRate, &Decoded);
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
    FMemory::Copy(Samples, Decoded, ByteCount);
    std::free(Decoded);
    return TUniquePtr<MSound>(new MSound(Samples, ByteCount, static_cast<int32>(SDL_AUDIO_S16), Channels, SampleRate));
}

MSound::MSound(uint8* InSamples, uint32 InByteCount, int32 InFormatCode, int32 InChannels, int32 InSampleRate)
    : Samples(InSamples), ByteCount(InByteCount), FormatCode(InFormatCode), Channels(InChannels), SampleRate(InSampleRate)
{
    const int32 FrameBytes = GetFrameBytes();
    const bool bHasFrames = FrameBytes > 0 && SampleRate > 0;
    Duration = bHasFrames ? static_cast<float>(ByteCount) / static_cast<float>(FrameBytes * SampleRate) : 0.0f;
}

TArray<float> MSound::GetPeaks(int32 Count) const
{
    // The samples as 32-bit mono, then the loudest in each part
    TArray<float> Peaks;
    if (Count <= 0)
    {
        return Peaks;
    }
    Peaks.SetNum(Count, 0.0f);
    SDL_AudioSpec Source;
    Source.format = static_cast<SDL_AudioFormat>(FormatCode);
    Source.channels = Channels;
    Source.freq = SampleRate;
    SDL_AudioSpec Mono;
    Mono.format = SDL_AUDIO_F32;
    Mono.channels = 1;
    Mono.freq = SampleRate;
    Uint8* Converted = nullptr;
    int ConvertedBytes = 0;
    if (!SDL_ConvertAudioSamples(&Source, Samples, static_cast<int>(ByteCount), &Mono, &Converted, &ConvertedBytes))
    {
        return Peaks;
    }
    const float* const Values = reinterpret_cast<const float*>(Converted);
    const int32 Frames = ConvertedBytes / static_cast<int32>(sizeof(float));
    for (int32 Frame = 0; Frame < Frames; ++Frame)
    {
        const int32 Part = static_cast<int32>(static_cast<int64>(Frame) * Count / FMath::Max(Frames, 1));
        Peaks[Part] = FMath::Max(Peaks[Part], FMath::Min(FMath::Abs(Values[Frame]), 1.0f));
    }
    SDL_free(Converted);
    return Peaks;
}

int32 MSound::GetFrameBytes() const
{
    return static_cast<int32>(SDL_AUDIO_BYTESIZE(static_cast<SDL_AudioFormat>(FormatCode))) * Channels;
}

FVector2 MSound::GetLevel(float Time) const
{
    const int32 FrameBytes = GetFrameBytes();
    const int32 FrameCount = FrameBytes > 0 ? static_cast<int32>(ByteCount) / FrameBytes : 0;
    const int32 First = FMath::Max(static_cast<int32>(Time * static_cast<float>(SampleRate)), 0);
    const int32 Count = FMath::Min(static_cast<int32>(LevelSeconds * static_cast<float>(SampleRate)), FrameCount - First);
    if (Count <= 0)
    {
        return FVector2::Zero();
    }
    SDL_AudioSpec Source;
    Source.format = static_cast<SDL_AudioFormat>(FormatCode);
    Source.channels = Channels;
    Source.freq = SampleRate;
    SDL_AudioSpec Stereo;
    Stereo.format = SDL_AUDIO_F32;
    Stereo.channels = 2;
    Stereo.freq = SampleRate;
    Uint8* Converted = nullptr;
    int ConvertedBytes = 0;
    if (!SDL_ConvertAudioSamples(&Source, Samples + static_cast<size_t>(First) * static_cast<size_t>(FrameBytes), Count * FrameBytes, &Stereo,
            &Converted, &ConvertedBytes))
    {
        return FVector2::Zero();
    }
    FVector2 Level;
    const float* const Values = reinterpret_cast<const float*>(Converted);
    for (int32 Frame = 0; Frame < ConvertedBytes / static_cast<int32>(sizeof(float) * 2); ++Frame)
    {
        Level.X = FMath::Max(Level.X, FMath::Abs(Values[Frame * 2]));
        Level.Y = FMath::Max(Level.Y, FMath::Abs(Values[Frame * 2 + 1]));
    }
    SDL_free(Converted);
    return Level;
}

MSound::~MSound()
{
    SDL_free(Samples);
}
