#include "Audio/MAudio.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/Data/FAudioSettings.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/Library/FAudioSpace.h"
#include "Audio/MSound.h"
#include "Components/MComponentRegistry.h"
#include "Misc/Library/FMemory.h"
#include "Settings/MSettings.h"
#include "World/MSession.h"

#include <SDL3/SDL.h>

static constexpr FLogCategory LogAudio = FLogCategory("Audio");

void MAudio::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::AfterWorld;
    Types.RegisterSubsystem<MAudio>(Type);
}

MAudio::~MAudio()
{
    Close();
}

void MAudio::Initialize(MSession& Session)
{
    AssetRegistry = Session.FindSubsystem<MAssetRegistry>();
    Settings = Session.FindSubsystem<MSettings>();
    ApplySettings();

    // Without SDL's audio or a device, the sounds still keep their time, silently
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        FLog::Info(LogAudio, "No audio: {}. Sounds play silently.", SDL_GetError());
        return;
    }
    bSubsystemStarted = true;
    Device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (Device == 0)
    {
        FLog::Info(LogAudio, "No audio device: {}. Sounds play silently.", SDL_GetError());
    }
}

void MAudio::OnSettingsChanged(const FStructInfo& Struct)
{
    if (&Struct == &FReflection::GetStruct<FAudioSettings>())
    {
        ApplySettings();
    }
}

void MAudio::ApplySettings()
{
    if (Settings == nullptr)
    {
        return;
    }
    const FAudioSettings& Values = Settings->GetSettings<FAudioSettings>();
    SetMasterVolume(Values.Volume);
    SetBusVolume("Music", Values.MusicVolume);
    SetBusVolume("Effects", Values.EffectsVolume);
    SetBusVolume("UI", Values.UIVolume);
}

void MAudio::Deinitialize()
{
    Close();
}

void MAudio::OnFrame(float DeltaTime)
{
    // Sounds whose files changed load fresh the next time
    if (AssetRegistry != nullptr)
    {
        for (const FAssetId Id : AssetRegistry->GetChangedAssets())
        {
            Sounds.Remove(Id);
        }
    }
    Update(DeltaTime);
}

void MAudio::Close()
{
    StopAll();
    if (Device != 0)
    {
        SDL_CloseAudioDevice(Device);
        Device = 0;
    }
    if (bSubsystemStarted)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        bSubsystemStarted = false;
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
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, FAudioAssetTypes::Sound);
    ENGINE_RETURN_IF_ERROR(SourcePath);
    TResult<TUniquePtr<MSound>> Loaded = MSound::Load(SourcePath.GetValue());
    ENGINE_RETURN_IF_ERROR(Loaded);
    TSharedPtr<MSound> Sound(Loaded.StealValue());
    Sound->Asset = Id;
    Sounds.Add(Id, TWeakPtr<MSound>(Sound));
    return Sound;
}

FSoundHandle MAudio::Play(const TSharedPtr<MSound>& Sound, const FSoundParams& Params)
{
    if (!Sound.IsValid())
    {
        return {};
    }
    FVoice Voice;
    Voice.Id = NextId++;
    Voice.Sound = Sound;
    Voice.Volume = FMath::Clamp(Params.Volume, 0.0f, 1.0f);
    Voice.Bus = Params.Bus;
    Voice.Position = Params.Position;
    Voice.bLoop = Params.bLoop;
    PlaceSamples(Voice);

    // A stream that converts the samples to the device's format; a loop starts with two copies
    if (Device != 0)
    {
        SDL_AudioSpec Recorded;
        Recorded.format = static_cast<SDL_AudioFormat>(Sound->FormatCode);
        Recorded.channels = Sound->Channels;
        Recorded.freq = Sound->SampleRate;
        SDL_AudioSpec Placed;
        Placed.format = SDL_AUDIO_F32;
        Placed.channels = 2;
        Placed.freq = Sound->SampleRate;
        const SDL_AudioSpec Source = Voice.Placed.IsEmpty() ? Recorded : Placed;
        SDL_AudioSpec Output;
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
        ApplyGain(Voice);
        FillStream(Voice);
        SDL_BindAudioStream(Device, Voice.Stream);
    }
    FLog::Verbose(LogAudio, "Sound {} plays: {:.2f} s{}, at volume {:.2f}, on {}.", Voice.Id, Sound->GetDuration(),
        Voice.bLoop ? " in a loop" : "", Voice.Volume, Voice.Bus);
    FSoundHandle Handle;
    Handle.Id = Voice.Id;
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
    SDL_AudioSpec Source;
    Source.format = static_cast<SDL_AudioFormat>(Sound.FormatCode);
    Source.channels = Sound.Channels;
    Source.freq = Sound.SampleRate;
    SDL_AudioSpec Stereo;
    Stereo.format = SDL_AUDIO_F32;
    Stereo.channels = 2;
    Stereo.freq = Sound.SampleRate;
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
    FMemory::Copy(Voice.Placed.GetData(), Converted, static_cast<size_t>(ConvertedBytes));
    SDL_free(Converted);
}

void MAudio::QueueSamples(const FVoice& Voice, float From)
{
    const MSound& Sound = *Voice.Sound;
    const bool bPlaced = !Voice.Placed.IsEmpty();
    const uint8* const Bytes = bPlaced ? Voice.Placed.GetData() : Sound.Samples;
    const int32 ByteCount = bPlaced ? Voice.Placed.Num() : static_cast<int32>(Sound.ByteCount);
    const int32 FrameBytes = bPlaced ? static_cast<int32>(sizeof(float) * 2) : Sound.GetFrameBytes();
    const int32 Skipped = FMath::Min(static_cast<int32>(From * static_cast<float>(Sound.SampleRate)) * FrameBytes, ByteCount);
    SDL_PutAudioStreamData(Voice.Stream, Bytes + Skipped, ByteCount - Skipped);
}

void MAudio::FillStream(const FVoice& Voice)
{
    if (Voice.Stream == nullptr)
    {
        return;
    }
    SDL_ClearAudioStream(Voice.Stream);
    QueueSamples(Voice, GetVoiceTime(Voice));
    if (Voice.bLoop)
    {
        QueueSamples(Voice);
        return;
    }
    SDL_FlushAudioStream(Voice.Stream);
}

float MAudio::GetVoiceTime(const FVoice& Voice)
{
    const float Duration = Voice.Sound->GetDuration();
    if (!Voice.bLoop || Duration <= 0.0f)
    {
        return FMath::Min(Voice.Elapsed, Duration);
    }
    return Voice.Elapsed - FMath::Floor(Voice.Elapsed / Duration) * Duration;
}

float MAudio::GetGain(const FVoice& Voice) const
{
    if (bMuted || IsBusMuted(Voice.Bus))
    {
        return 0.0f;
    }
    const float Distance =
        Voice.Position.IsSet() ? FAudioSpace::GetAttenuation(Listener, Voice.Position.GetValue(), Hearing) : 1.0f;
    return Voice.Volume * GetBusVolume(Voice.Bus) * MasterVolume * Distance;
}

void MAudio::ApplyGain(const FVoice& Voice) const
{
    if (Voice.Stream != nullptr)
    {
        SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
    }
}

void MAudio::ApplyGains() const
{
    for (const FVoice& Voice : Voices)
    {
        ApplyGain(Voice);
    }
}

int32 MAudio::FindVoiceIndex(FSoundHandle Handle) const
{
    return Voices.IndexOfByPredicate([Handle](const FVoice& Voice)
    {
        return Voice.Id == Handle.Id;
    });
}

MAudio::FVoice* MAudio::FindVoice(FSoundHandle Handle)
{
    const int32 Index = FindVoiceIndex(Handle);
    return Index == IndexNone ? nullptr : &Voices[Index];
}

void MAudio::SetBusVolume(FStringView Bus, float Volume)
{
    BusVolumes.Add(FString(Bus), FMath::Clamp(Volume, 0.0f, 1.0f));
    ApplyGains();
}

float MAudio::GetBusVolume(FStringView Bus) const
{
    const float* const Volume = BusVolumes.Find(FString(Bus));
    return Volume != nullptr ? *Volume : 1.0f;
}

void MAudio::SetMuted(bool bInMuted)
{
    bMuted = bInMuted;
    ApplyGains();
}

void MAudio::SetBusMuted(FStringView Bus, bool bInMuted)
{
    const FString Name = FString(Bus);
    if (bInMuted)
    {
        MutedBuses.AddUnique(Name);
    }
    else
    {
        MutedBuses.Remove(Name);
    }
    ApplyGains();
}

TArray<FPlayingSound> MAudio::GetPlaying() const
{
    TArray<FPlayingSound> Playing;
    Playing.Reserve(Voices.Num());
    for (const FVoice& Voice : Voices)
    {
        FPlayingSound Sound;
        Sound.Handle.Id = Voice.Id;
        Sound.Asset = Voice.Sound->Asset;
        Sound.Bus = Voice.Bus;
        Sound.Volume = GetGain(Voice);
        Sound.bLoop = Voice.bLoop;
        FVector2 Sides = FVector2(1.0f, 1.0f);
        if (Voice.Position.IsSet())
        {
            const FVector2 Position = Voice.Position.GetValue();
            Sound.Distance = FVector2::Distance(Listener, Position);
            Sound.Pan = FAudioSpace::GetPan(Listener, Position, Hearing);
            FAudioSpace::GetSpeakerGains(Sound.Pan.GetValue(), Sides.X, Sides.Y);
        }
        if (!Voice.bPaused && Sound.Volume > 0.0f)
        {
            const FVector2 Level = Voice.Sound->GetLevel(GetVoiceTime(Voice));
            Sound.Level = FVector2(Level.X * Sides.X, Level.Y * Sides.Y) * Sound.Volume;
        }
        Playing.Add(MoveTemp(Sound));
    }
    return Playing;
}

void MAudio::SetPosition(FSoundHandle Handle, FVector2 Position)
{
    FVoice* const Voice = FindVoice(Handle);
    if (Voice != nullptr && Voice->Position.IsSet())
    {
        Voice->Position = Position;
    }
}

void MAudio::Stop(FSoundHandle Handle)
{
    const int32 Index = FindVoiceIndex(Handle);
    if (Index != IndexNone)
    {
        Release(Voices[Index]);
        Voices.RemoveAt(Index);
    }
}

void MAudio::SetPaused(FSoundHandle Handle, bool bPaused)
{
    FVoice* const Voice = FindVoice(Handle);
    if (Voice == nullptr || Voice->bPaused == bPaused)
    {
        return;
    }
    Voice->bPaused = bPaused;

    // A stream taken off the device keeps what it has queued until it goes back on
    if (Voice->Stream != nullptr && bPaused)
    {
        SDL_UnbindAudioStream(Voice->Stream);
    }
    else if (Voice->Stream != nullptr)
    {
        SDL_BindAudioStream(Device, Voice->Stream);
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
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Volume = FMath::Clamp(Volume, 0.0f, 1.0f);
        ApplyGain(*Voice);
    }
}

void MAudio::Seek(FSoundHandle Handle, float Time)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Elapsed = FMath::Clamp(Time, 0.0f, Voice->Sound->GetDuration());
        FillStream(*Voice);
    }
}

void MAudio::SetLoop(FSoundHandle Handle, bool bLoop)
{
    FVoice* const Voice = FindVoice(Handle);
    if (Voice != nullptr && Voice->bLoop != bLoop)
    {
        // The stream holds the copies of the old way, so it fills anew from here
        Voice->Elapsed = GetVoiceTime(*Voice);
        Voice->bLoop = bLoop;
        FillStream(*Voice);
    }
}

TOptional<float> MAudio::GetTime(FSoundHandle Handle) const
{
    const int32 Index = FindVoiceIndex(Handle);
    return Index == IndexNone ? TOptional<float>() : TOptional<float>(GetVoiceTime(Voices[Index]));
}

bool MAudio::IsPlaying(FSoundHandle Handle) const
{
    return FindVoiceIndex(Handle) != IndexNone;
}

void MAudio::SetMasterVolume(float Volume)
{
    MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
    ApplyGains();
}

void MAudio::Update(float DeltaTime)
{
    // Refills loops when under one copy is left, follows the listener, and drops finished sounds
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
