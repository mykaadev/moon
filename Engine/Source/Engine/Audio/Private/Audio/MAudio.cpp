#include "Audio/MAudio.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/Library/FAudioSpace.h"
#include "Audio/MSound.h"

#include <cstring>

#include <SDL3/SDL.h>

static constexpr FLogCategory LogAudio{"Audio"};

TUniquePtr<MAudio> MAudio::Create()
{
    // Without SDL's audio or a device, the sounds still keep their time, silently
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        FLog::Info(LogAudio, "No audio: {}. Sounds play silently.", SDL_GetError());
        return TUniquePtr<MAudio>(new MAudio(0, false));
    }
    const SDL_AudioDeviceID Device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (Device == 0)
    {
        FLog::Info(LogAudio, "No audio device: {}. Sounds play silently.", SDL_GetError());
    }
    return TUniquePtr<MAudio>(new MAudio(Device, true));
}

MAudio::MAudio(uint32 InDevice, bool bInSubsystemStarted)
    : Device(InDevice), bSubsystemStarted(bInSubsystemStarted)
{
}

MAudio::~MAudio()
{
    StopAll();
    if (Device != 0)
    {
        SDL_CloseAudioDevice(Device);
    }
    if (bSubsystemStarted)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

void MAudio::Release(FVoice& Voice)
{
    if (Voice.Stream != nullptr)
    {
        SDL_DestroyAudioStream(Voice.Stream);
        Voice.Stream = nullptr;
    }
}

TResult<TSharedPtr<MSound>> MAudio::LoadSound(const MAssetRegistry& Assets, FAssetId Id)
{
    if (const TWeakPtr<MSound>* const Cached = Sounds.Find(Id))
    {
        if (TSharedPtr<MSound> Alive = Cached->Pin())
        {
            return Alive;
        }
    }
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, EAssetType::Sound);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    TResult<TUniquePtr<MSound>> Loaded = MSound::Load(SourcePath.GetValue());
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MSound> Sound(Loaded.StealValue());
    Sounds.Add(Id, TWeakPtr<MSound>(Sound));
    return Sound;
}

void MAudio::ForgetChanged(const MAssetRegistry& Assets)
{
    for (const FAssetId Id : Assets.GetChangedAssets())
    {
        Sounds.Remove(Id);
    }
}

FSoundHandle MAudio::Play(const TSharedPtr<MSound>& Sound, const FSoundParams& Params)
{
    if (!Sound.IsValid())
    {
        return {};
    }
    FVoice Voice{.Id = NextId++, .Sound = Sound, .Volume = FMath::Clamp(Params.Volume, 0.0f, 1.0f), .Bus = Params.Bus, .Position = Params.Position, .bLoop = Params.bLoop};
    PlaceSamples(Voice);

    // A stream that turns the samples' format into the device's. A loop starts with two copies, so it never runs dry between frames
    if (Device != 0)
    {
        const SDL_AudioSpec Source = Voice.Placed.IsEmpty() ? SDL_AudioSpec{.format = static_cast<SDL_AudioFormat>(Sound->FormatCode), .channels = Sound->Channels, .freq = Sound->SampleRate}
                                                            : SDL_AudioSpec{.format = SDL_AUDIO_F32, .channels = 2, .freq = Sound->SampleRate};
        SDL_AudioSpec Output{};
        if (!SDL_GetAudioDeviceFormat(Device, &Output, nullptr))
        {
            Output = Source;
        }
        Voice.Stream = SDL_CreateAudioStream(&Source, &Output);
        if (Voice.Stream == nullptr)
        {
            FLog::Warning(LogAudio, "A sound cannot play: {}", SDL_GetError());
            return {};
        }
        SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
        for (int32 Copy = 0; Copy < (Voice.bLoop ? 2 : 1); ++Copy)
        {
            QueueSamples(Voice);
        }
        if (!Voice.bLoop)
        {
            SDL_FlushAudioStream(Voice.Stream);
        }
        SDL_BindAudioStream(Device, Voice.Stream);
    }
    FLog::Verbose(LogAudio, "Sound {} plays: {:.2f} s{}, at volume {:.2f}, on {}.", Voice.Id, Sound->GetDuration(), Voice.bLoop ? " in a loop" : "", Voice.Volume, Voice.Bus);
    const FSoundHandle Handle{.Id = Voice.Id};
    Voices.Add(MoveTemp(Voice));
    return Handle;
}

void MAudio::PlaceSamples(FVoice& Voice) const
{
    if (!Voice.Position.IsSet())
    {
        return;
    }

    // The sound as 32-bit stereo, then each speaker's gain for the sound's side
    const MSound& Sound = *Voice.Sound;
    const SDL_AudioSpec Source{.format = static_cast<SDL_AudioFormat>(Sound.FormatCode), .channels = Sound.Channels, .freq = Sound.SampleRate};
    const SDL_AudioSpec Stereo{.format = SDL_AUDIO_F32, .channels = 2, .freq = Sound.SampleRate};
    Uint8* Converted = nullptr;
    int ConvertedBytes = 0;
    if (!SDL_ConvertAudioSamples(&Source, Sound.Samples, static_cast<int>(Sound.ByteCount), &Stereo, &Converted, &ConvertedBytes))
    {
        Voice.Placed.SetNum(0);
        return;
    }
    float Left = 1.0f;
    float Right = 1.0f;
    FAudioSpace::GetSpeakerGains(FAudioSpace::GetPan(Listener, Voice.Position.GetValue(), Hearing), Left, Right);
    float* const Samples = reinterpret_cast<float*>(Converted);
    const int32 Frames = ConvertedBytes / static_cast<int32>(sizeof(float) * 2);
    for (int32 Frame = 0; Frame < Frames; ++Frame)
    {
        Samples[Frame * 2] *= Left;
        Samples[Frame * 2 + 1] *= Right;
    }
    Voice.Placed.SetNum(ConvertedBytes);
    std::memcpy(Voice.Placed.GetData(), Converted, static_cast<std::size_t>(ConvertedBytes));
    SDL_free(Converted);
}

void MAudio::QueueSamples(const FVoice& Voice)
{
    if (Voice.Placed.IsEmpty())
    {
        SDL_PutAudioStreamData(Voice.Stream, Voice.Sound->Samples, static_cast<int>(Voice.Sound->ByteCount));
        return;
    }
    SDL_PutAudioStreamData(Voice.Stream, Voice.Placed.GetData(), Voice.Placed.Num());
}

float MAudio::GetGain(const FVoice& Voice) const
{
    const float Distance = Voice.Position.IsSet() ? FAudioSpace::GetAttenuation(Listener, Voice.Position.GetValue(), Hearing) : 1.0f;
    return Voice.Volume * GetBusVolume(Voice.Bus) * MasterVolume * Distance;
}

void MAudio::SetBusVolume(FStringView Bus, float Volume)
{
    BusVolumes.Add(FString(Bus), FMath::Clamp(Volume, 0.0f, 1.0f));
    for (const FVoice& Voice : Voices)
    {
        if (Voice.Stream != nullptr)
        {
            SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
        }
    }
}

float MAudio::GetBusVolume(FStringView Bus) const
{
    const float* const Volume = BusVolumes.Find(FString(Bus));
    return Volume != nullptr ? *Volume : 1.0f;
}

void MAudio::SetPosition(FSoundHandle Handle, FVector2 Position)
{
    for (FVoice& Voice : Voices)
    {
        if (Voice.Id == Handle.Id && Voice.Position.IsSet())
        {
            Voice.Position = Position;
        }
    }
}

void MAudio::Stop(FSoundHandle Handle)
{
    for (int32 Index = 0; Index < Voices.Num(); ++Index)
    {
        if (Voices[Index].Id == Handle.Id)
        {
            Release(Voices[Index]);
            Voices.RemoveAt(Index);
            return;
        }
    }
}

void MAudio::SetPaused(FSoundHandle Handle, bool bPaused)
{
    for (FVoice& Voice : Voices)
    {
        if (Voice.Id != Handle.Id || Voice.bPaused == bPaused)
        {
            continue;
        }
        Voice.bPaused = bPaused;

        // A stream taken off the device keeps what it has queued until it goes back on
        if (Voice.Stream != nullptr && bPaused)
        {
            SDL_UnbindAudioStream(Voice.Stream);
        }
        else if (Voice.Stream != nullptr)
        {
            SDL_BindAudioStream(Device, Voice.Stream);
        }
        return;
    }
}

void MAudio::StopAll()
{
    for (FVoice& Voice : Voices)
    {
        Release(Voice);
    }
    Voices.SetNum(0);
}

void MAudio::SetVolume(FSoundHandle Handle, float Volume)
{
    for (FVoice& Voice : Voices)
    {
        if (Voice.Id == Handle.Id)
        {
            Voice.Volume = FMath::Clamp(Volume, 0.0f, 1.0f);
            if (Voice.Stream != nullptr)
            {
                SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
            }
            return;
        }
    }
}

bool MAudio::IsPlaying(FSoundHandle Handle) const
{
    for (const FVoice& Voice : Voices)
    {
        if (Voice.Id == Handle.Id)
        {
            return true;
        }
    }
    return false;
}

void MAudio::SetMasterVolume(float Volume)
{
    MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
    for (const FVoice& Voice : Voices)
    {
        if (Voice.Stream != nullptr)
        {
            SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
        }
    }
}

void MAudio::Update(float DeltaTime)
{
    // A loop gets another copy once less than one is left, placed again from where it is now; a
    // placed sound's loudness follows the listener; a sound that played out goes
    for (int32 Index = Voices.Num() - 1; Index >= 0; --Index)
    {
        FVoice& Voice = Voices[Index];
        if (Voice.bPaused)
        {
            continue;
        }
        Voice.Elapsed += DeltaTime;
        bool bFinished = false;
        if (Voice.Stream != nullptr)
        {
            const int32 Queued = SDL_GetAudioStreamQueued(Voice.Stream);
            const int32 Copy = Voice.Placed.IsEmpty() ? static_cast<int32>(Voice.Sound->ByteCount) : Voice.Placed.Num();
            if (Voice.bLoop && Queued < Copy)
            {
                PlaceSamples(Voice);
                QueueSamples(Voice);
            }
            if (Voice.Position.IsSet())
            {
                SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
            }
            bFinished = !Voice.bLoop && Queued <= 0 && SDL_GetAudioStreamAvailable(Voice.Stream) <= 0;
        }
        else
        {
            bFinished = !Voice.bLoop && Voice.Elapsed >= Voice.Sound->GetDuration();
        }
        if (bFinished)
        {
            Release(Voice);
            Voices.RemoveAt(Index);
        }
    }
}
