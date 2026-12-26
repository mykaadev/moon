#include "Audio/Assets/ASoundAsset.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"

#include <SDL3/SDL.h>

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

// How long the moment is that GetLevel listens to, in seconds
static constexpr float LevelSeconds = 0.03f;

// From how many bytes on an Ogg file decodes on a worker: a few seconds of sound, whose decoding takes a good part of a frame
static constexpr int32 LongFileBytes = 64 * 1024;

// The most samples of a channel that one Ogg frame can hold
static constexpr int32 MaxOggFrame = 4096;

TResult<TUniquePtr<ASoundAsset>> ASoundAsset::Load(FStringView Path, MJobSystem* Jobs)
{
    // An asset file holds the sound's file; an Ogg file starts with OggS
    TResult<TArray<uint8>> Bytes = LAssetFileLibrary::ReadBytes(Path);
    ENGINE_RETURN_IF_ERROR(Bytes);
    if (Bytes->Num() >= 4 && FStringView(reinterpret_cast<const char*>(Bytes->GetData()), 4) == "OggS")
    {
        return LoadOgg(Bytes.StealValue(), Path, Jobs);
    }
    SDL_AudioSpec Spec;
    TSharedPtr<FSampleData> Samples = MakeShared<FSampleData>();
    SDL_IOStream* const Stream = SDL_IOFromConstMem(Bytes->GetData(), static_cast<size_t>(Bytes->Num()));
    if (Stream == nullptr || !SDL_LoadWAV_IO(Stream, true, &Spec, &Samples->Data, &Samples->ByteCount))
    {
        return MakeError("The sound '{}' cannot be read: {}", Path, SDL_GetError());
    }
    return TUniquePtr<ASoundAsset>(new ASoundAsset(MoveTemp(Samples), static_cast<int32>(Spec.format), Spec.channels, Spec.freq));
}

TResult<TUniquePtr<ASoundAsset>> ASoundAsset::LoadOgg(TArray<uint8> Bytes, FStringView Path, MJobSystem* Jobs)
{
    // The start of the file says how its samples come, and its end how many there are
    const bool bLong = Bytes.Num() > LongFileBytes;
    TSharedPtr<FSampleData> Samples = MakeShared<FSampleData>();
    Samples->File = MoveTemp(Bytes);
    stb_vorbis* const Ogg = stb_vorbis_open_memory(Samples->File.GetData(), Samples->File.Num(), nullptr, nullptr);
    if (Ogg == nullptr)
    {
        return MakeError("The sound '{}' cannot be read: it is not an Ogg Vorbis file, or it is damaged.", Path);
    }
    const stb_vorbis_info Info = stb_vorbis_get_info(Ogg);
    TUniquePtr<ASoundAsset> Sound(
        new ASoundAsset(Samples, static_cast<int32>(SDL_AUDIO_S16), Info.channels, static_cast<int32>(Info.sample_rate)));
    Sound->FileFrames = Jobs != nullptr && bLong ? stb_vorbis_stream_length_in_samples(Ogg) : 0;
    if (Sound->FileFrames > 0)
    {
        Sound->Jobs = Jobs;
        Sound->Decoding = Jobs->Start(1, 1, [Samples, Ogg, File = FString(Path)](int32, int32, int32)
        {
            DecodeOgg(Ogg, File, *Samples);
        });
        return Sound;
    }
    DecodeOgg(Ogg, Path, *Samples);
    if (!Samples->Error.IsEmpty())
    {
        return MakeError("{}", Samples->Error);
    }
    return Sound;
}

void ASoundAsset::DecodeOgg(stb_vorbis* Ogg, FStringView Path, FSampleData& Into)
{
    // The memory doubles whenever the next frame may not fit, and is cut to size at the end
    const int32 Channels = stb_vorbis_get_info(Ogg).channels;
    const int32 Room = Channels * MaxOggFrame;
    short* Decoded = nullptr;
    int32 Size = 0;
    int32 Used = 0;
    int32 Frames = 0;
    do
    {
        if (Used + Room > Size)
        {
            Size = LMathLibrary::Max(Size * 2, Room);
            short* const Larger = static_cast<short*>(SDL_realloc(Decoded, static_cast<size_t>(Size) * sizeof(short)));
            if (Larger == nullptr)
            {
                Into.Error = FString::Format("The sound '{}' needs more memory than there is.", Path);
                break;
            }
            Decoded = Larger;
        }
        Frames = stb_vorbis_get_frame_short_interleaved(Ogg, Channels, Decoded + Used, Size - Used);
        Used += Frames * Channels;
    } while (Frames > 0);
    stb_vorbis_close(Ogg);
    Into.File = TArray<uint8>();
    if (Into.Error.IsEmpty() && Used == 0)
    {
        Into.Error = FString::Format("The sound '{}' cannot be read: it is not an Ogg Vorbis file, or it is damaged.", Path);
    }
    if (!Into.Error.IsEmpty())
    {
        SDL_free(Decoded);
        return;
    }
    Into.ByteCount = static_cast<uint32>(Used) * sizeof(short);
    void* const Cut = SDL_realloc(Decoded, Into.ByteCount);
    Into.Data = static_cast<uint8*>(Cut != nullptr ? Cut : Decoded);
}

ASoundAsset::FSampleData::~FSampleData()
{
    SDL_free(Data);
}

ASoundAsset::ASoundAsset(TSharedPtr<FSampleData> InSamples, int32 InFormatCode, int32 InChannels, int32 InSampleRate)
    : Samples(MoveTemp(InSamples)), FormatCode(InFormatCode), Channels(InChannels), SampleRate(InSampleRate)
{
}

bool ASoundAsset::IsDecoded() const
{
    return MJobSystem::IsDone(Decoding);
}

FStringView ASoundAsset::GetProblem() const
{
    return IsDecoded() ? FStringView(Samples->Error) : FStringView();
}

float ASoundAsset::GetDuration() const
{
    const int32 FrameBytes = GetFrameBytes();
    if (FrameBytes <= 0 || SampleRate <= 0)
    {
        return 0.0f;
    }
    const uint32 ByteCount = IsDecoded() ? Samples->ByteCount : FileFrames * static_cast<uint32>(FrameBytes);
    return static_cast<float>(ByteCount) / static_cast<float>(FrameBytes * SampleRate);
}

TArray<float> ASoundAsset::GetPeaks(int32 Count) const
{
    // The samples as 32-bit mono, then the loudest in each part
    TArray<float> Peaks;
    if (Count <= 0)
    {
        return Peaks;
    }
    Peaks.SetNum(Count, 0.0f);
    if (!IsDecoded())
    {
        Jobs->WaitOwn(Decoding);
    }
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
    if (!SDL_ConvertAudioSamples(&Source, Samples->Data, static_cast<int>(Samples->ByteCount), &Mono, &Converted, &ConvertedBytes))
    {
        return Peaks;
    }
    const float* const Values = reinterpret_cast<const float*>(Converted);
    const int32 Frames = ConvertedBytes / static_cast<int32>(sizeof(float));
    for (int32 Frame = 0; Frame < Frames; ++Frame)
    {
        const int32 Part = static_cast<int32>(static_cast<int64>(Frame) * Count / LMathLibrary::Max(Frames, 1));
        Peaks[Part] = LMathLibrary::Max(Peaks[Part], LMathLibrary::Min(LMathLibrary::Abs(Values[Frame]), 1.0f));
    }
    SDL_free(Converted);
    return Peaks;
}

int32 ASoundAsset::GetFrameBytes() const
{
    return static_cast<int32>(SDL_AUDIO_BYTESIZE(static_cast<SDL_AudioFormat>(FormatCode))) * Channels;
}

FVector2 ASoundAsset::GetLevel(float Time) const
{
    if (!IsDecoded())
    {
        return FVector2::Zero();
    }
    const int32 FrameBytes = GetFrameBytes();
    const int32 FrameCount = FrameBytes > 0 ? static_cast<int32>(Samples->ByteCount) / FrameBytes : 0;
    const int32 First = LMathLibrary::Max(static_cast<int32>(Time * static_cast<float>(SampleRate)), 0);
    const int32 Count = LMathLibrary::Min(static_cast<int32>(LevelSeconds * static_cast<float>(SampleRate)), FrameCount - First);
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
    if (!SDL_ConvertAudioSamples(&Source, Samples->Data + static_cast<size_t>(First) * static_cast<size_t>(FrameBytes), Count * FrameBytes, &Stereo,
            &Converted, &ConvertedBytes))
    {
        return FVector2::Zero();
    }
    FVector2 Level;
    const float* const Values = reinterpret_cast<const float*>(Converted);
    for (int32 Frame = 0; Frame < ConvertedBytes / static_cast<int32>(sizeof(float) * 2); ++Frame)
    {
        Level.X = LMathLibrary::Max(Level.X, LMathLibrary::Abs(Values[Frame * 2]));
        Level.Y = LMathLibrary::Max(Level.Y, LMathLibrary::Abs(Values[Frame * 2 + 1]));
    }
    SDL_free(Converted);
    return Level;
}
