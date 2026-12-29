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
    Uint8* Read = nullptr;
    Uint32 ReadBytes = 0;
    if (Stream == nullptr || !SDL_LoadWAV_IO(Stream, true, &Spec, &Read, &ReadBytes))
    {
        return MakeError("The sound '{}' cannot be read: {}", Path, SDL_GetError());
    }

    // The mixer knows one format: 16 bits, for one or two speakers
    SDL_AudioSpec Wanted = Spec;
    Wanted.format = SDL_AUDIO_S16;
    Wanted.channels = LMathLibrary::Min(Spec.channels, 2);
    int Bytes16 = static_cast<int>(ReadBytes);
    if (Wanted.format != Spec.format || Wanted.channels != Spec.channels)
    {
        Uint8* Converted = nullptr;
        const bool bConverted = SDL_ConvertAudioSamples(&Spec, Read, static_cast<int>(ReadBytes), &Wanted, &Converted, &Bytes16);
        SDL_free(Read);
        if (!bConverted)
        {
            return MakeError("The sound '{}' cannot be read: {}", Path, SDL_GetError());
        }
        Read = Converted;
    }
    Samples->Data = reinterpret_cast<int16*>(Read);
    Samples->Frames = static_cast<uint32>(Bytes16) / (sizeof(int16) * static_cast<uint32>(Wanted.channels));
    return TUniquePtr<ASoundAsset>(new ASoundAsset(MoveTemp(Samples), Wanted.channels, Wanted.freq));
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
    TUniquePtr<ASoundAsset> Sound(new ASoundAsset(Samples, LMathLibrary::Min(Info.channels, 2), static_cast<int32>(Info.sample_rate)));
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
    const int32 Channels = LMathLibrary::Min(stb_vorbis_get_info(Ogg).channels, 2);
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
    Into.Frames = static_cast<uint32>(Used / Channels);
    void* const Cut = SDL_realloc(Decoded, static_cast<size_t>(Used) * sizeof(short));
    Into.Data = static_cast<int16*>(Cut != nullptr ? Cut : Decoded);
}

ASoundAsset::FSampleData::~FSampleData()
{
    SDL_free(Data);
}

ASoundAsset::ASoundAsset(TSharedPtr<FSampleData> InSamples, int32 InChannels, int32 InSampleRate)
    : Samples(MoveTemp(InSamples)), Channels(InChannels), SampleRate(InSampleRate)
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
    const uint32 Frames = IsDecoded() ? Samples->Frames : FileFrames;
    return SampleRate > 0 ? static_cast<float>(Frames) / static_cast<float>(SampleRate) : 0.0f;
}

TArray<float> ASoundAsset::GetPeaks(int32 Count) const
{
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
    const int64 Frames = Samples->Frames;
    for (int64 Frame = 0; Frame < Frames; ++Frame)
    {
        float Middle = 0.0f;
        for (int32 Channel = 0; Channel < Channels; ++Channel)
        {
            Middle += static_cast<float>(Samples->Data[Frame * Channels + Channel]);
        }
        float& Peak = Peaks[static_cast<int32>(Frame * Count / Frames)];
        Peak = LMathLibrary::Max(Peak, LMathLibrary::Abs(Middle) / (32768.0f * static_cast<float>(Channels)));
    }
    return Peaks;
}

FVector2 ASoundAsset::GetLevel(float Time) const
{
    if (!IsDecoded())
    {
        return FVector2::Zero();
    }
    const int64 First = LMathLibrary::Max<int64>(static_cast<int64>(Time * static_cast<float>(SampleRate)), 0);
    const int64 End = LMathLibrary::Min<int64>(First + static_cast<int64>(LevelSeconds * static_cast<float>(SampleRate)), Samples->Frames);
    FVector2 Level;
    for (int64 Frame = First; Frame < End; ++Frame)
    {
        const int16* const Sides = Samples->Data + Frame * Channels;
        Level.X = LMathLibrary::Max(Level.X, LMathLibrary::Abs(static_cast<float>(Sides[0])));
        Level.Y = LMathLibrary::Max(Level.Y, LMathLibrary::Abs(static_cast<float>(Sides[Channels - 1])));
    }
    return Level * (1.0f / 32768.0f);
}
