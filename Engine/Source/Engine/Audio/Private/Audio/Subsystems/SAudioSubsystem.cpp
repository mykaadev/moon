#include "Audio/Subsystems/SAudioSubsystem.h"

#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Libraries/LAudioSpaceLibrary.h"
#include "Audio/Objects/MPannedStream.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Audio/Types/FAudioSettings.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

#include <SDL3/SDL.h>

static constexpr FLogCategory LogAudio = FLogCategory("Audio");

void SAudioSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::AfterWorld;
    Types.RegisterSubsystem<SAudioSubsystem>(Type);
}

SAudioSubsystem::SAudioSubsystem() = default;

SAudioSubsystem::~SAudioSubsystem()
{
    Close();
}

void SAudioSubsystem::PlayUnheard()
{
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
}

void SAudioSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Settings = Session.FindSubsystem<MSettingRegistry>();
    ApplySettings();

    // Without SDL's audio or a device, the sounds still keep their time, silently
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        LLogLibrary::Info(LogAudio, "No audio: {}. Sounds play silently.", SDL_GetError());
        return;
    }
    bSubsystemStarted = true;
    Device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (Device == 0)
    {
        LLogLibrary::Info(LogAudio, "No audio device: {}. Sounds play silently.", SDL_GetError());
    }
}

void SAudioSubsystem::OnSettingsChanged(const FStructInfo& Struct)
{
    if (&Struct == &LReflectionLibrary::GetStruct<FAudioSettings>())
    {
        ApplySettings();
    }
}

void SAudioSubsystem::ApplySettings()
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

void SAudioSubsystem::Deinitialize()
{
    Close();
}

void SAudioSubsystem::OnFrame(float DeltaTime)
{
    Update(DeltaTime);
}

void SAudioSubsystem::Close()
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

void SAudioSubsystem::Release(FVoice& Voice)
{
    // The panned stream takes from the other one, so it goes first
    Voice.Panned.Reset();
    if (Voice.Stream != nullptr)
    {
        SDL_DestroyAudioStream(Voice.Stream);
        Voice.Stream = nullptr;
    }
}

SDL_AudioStream* SAudioSubsystem::GetDeviceStream(const FVoice& Voice)
{
    return Voice.Panned.IsValid() ? Voice.Panned->GetStream() : Voice.Stream;
}

TResult<TSharedPtr<ASoundAsset>> SAudioSubsystem::LoadSound(const MAssetRegistry& Assets, FAssetId Id)
{
    const TWeakPtr<ASoundAsset>* const Cached = Sounds.Find(Assets, Id);
    TSharedPtr<ASoundAsset> Sound = Cached != nullptr ? Cached->Pin() : TSharedPtr<ASoundAsset>();
    if (!Sound.IsValid())
    {
        const TResult<FString> SourcePath = Assets.FindFile(Id, FAudioAssetTypes::Sound);
        ENGINE_RETURN_IF_ERROR(SourcePath);
        TResult<TUniquePtr<ASoundAsset>> Loaded = ASoundAsset::Load(SourcePath.GetValue(), Jobs);
        ENGINE_RETURN_IF_ERROR(Loaded);
        Sound = TSharedPtr<ASoundAsset>(Loaded.StealValue());
        Sound->Asset = Id;
        Sounds.Add(Id, TWeakPtr<ASoundAsset>(Sound));
    }

    // A file that a worker found damaged fails from then on like one that Load finds damaged
    if (const FStringView Problem = Sound->GetProblem(); !Problem.IsEmpty())
    {
        return MakeError("{}", Problem);
    }
    return Sound;
}

FSoundHandle SAudioSubsystem::Play(const TSharedPtr<ASoundAsset>& Sound, const FSoundParams& Params)
{
    if (!Sound.IsValid())
    {
        return {};
    }
    FVoice Voice;
    Voice.Id = NextId++;
    Voice.Sound = Sound;
    Voice.Volume = LMathLibrary::Clamp(Params.Volume, 0.0f, 1.0f);
    Voice.Bus = Params.Bus;
    Voice.Position = Params.Position;
    Voice.bLoop = Params.bLoop;

    // Update starts a voice whose sound still decodes
    if (Sound->IsDecoded() && !StartVoice(Voice))
    {
        return {};
    }
    FSoundHandle Handle;
    Handle.Id = Voice.Id;
    Voices.Add(MoveTemp(Voice));
    return Handle;
}

bool SAudioSubsystem::StartVoice(FVoice& Voice)
{
    const ASoundAsset& Sound = *Voice.Sound;
    if (const FStringView Problem = Sound.GetProblem(); !Problem.IsEmpty())
    {
        LLogLibrary::Warning(LogAudio, "{}", Problem);
        return false;
    }

    // A stream that converts the samples to the device's format; a loop starts with two copies
    if (Device != 0)
    {
        SDL_AudioSpec Source;
        Source.format = static_cast<SDL_AudioFormat>(Sound.FormatCode);
        Source.channels = Sound.Channels;
        Source.freq = Sound.SampleRate;
        SDL_AudioSpec Output;
        if (!SDL_GetAudioDeviceFormat(Device, &Output, nullptr))
        {
            Output = Source;
        }
        Voice.Stream = SDL_CreateAudioStream(&Source, &Output);
        if (Voice.Stream != nullptr && Voice.Position.IsSet())
        {
            Voice.Panned = MPannedStream::Create(*Voice.Stream, Output);
        }
        if (Voice.Stream == nullptr || Voice.Position.IsSet() != Voice.Panned.IsValid())
        {
            LLogLibrary::Warning(LogAudio, "A sound cannot play: {}", SDL_GetError());
            Release(Voice);
            return false;
        }
        ApplyGain(Voice);
        FillStream(Voice);
        SDL_BindAudioStream(Device, GetDeviceStream(Voice));
    }
    LLogLibrary::Verbose(LogAudio, "Sound {} plays: {:.2f} s{}, at volume {:.2f}, on {}.", Voice.Id, Sound.GetDuration(),
        Voice.bLoop ? " in a loop" : "", Voice.Volume, Voice.Bus);
    Voice.bStarted = true;
    return true;
}

void SAudioSubsystem::QueueSamples(const FVoice& Voice, float From)
{
    const ASoundAsset& Sound = *Voice.Sound;
    const int32 ByteCount = static_cast<int32>(Sound.Samples->ByteCount);
    const int32 Skipped = LMathLibrary::Min(static_cast<int32>(From * static_cast<float>(Sound.SampleRate)) * Sound.GetFrameBytes(), ByteCount);
    SDL_PutAudioStreamData(Voice.Stream, Sound.Samples->Data + Skipped, ByteCount - Skipped);
}

void SAudioSubsystem::FillStream(const FVoice& Voice)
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

float SAudioSubsystem::GetVoiceTime(const FVoice& Voice)
{
    const float Duration = Voice.Sound->GetDuration();
    if (!Voice.bLoop || Duration <= 0.0f)
    {
        return LMathLibrary::Min(Voice.Elapsed, Duration);
    }
    return Voice.Elapsed - LMathLibrary::Floor(Voice.Elapsed / Duration) * Duration;
}

float SAudioSubsystem::GetNextLook(const FVoice& Voice)
{
    // A loop has one copy or more after a look, which lasts at least half of its time longer. Another sound cannot be over
    // before its end, but for the little that the device is ahead of the frames
    static constexpr float MostAhead = 0.1f;
    const float Duration = Voice.Sound->GetDuration();
    return Voice.bLoop ? Voice.Elapsed + Duration * 0.5f : LMathLibrary::Max(Duration - MostAhead, Voice.Elapsed);
}

float SAudioSubsystem::GetGain(const FVoice& Voice) const
{
    if (bMuted || IsBusMuted(Voice.Bus))
    {
        return 0.0f;
    }
    const float Distance =
        Voice.Position.IsSet() ? LAudioSpaceLibrary::GetAttenuation(Listener, Voice.Position.GetValue(), Hearing) : 1.0f;
    return Voice.Volume * GetBusVolume(Voice.Bus) * MasterVolume * Distance;
}

void SAudioSubsystem::ApplyGain(const FVoice& Voice) const
{
    if (Voice.Stream != nullptr)
    {
        SDL_SetAudioStreamGain(Voice.Stream, GetGain(Voice));
    }
    if (Voice.Panned.IsValid())
    {
        Voice.Panned->SetPan(LAudioSpaceLibrary::GetPan(Listener, Voice.Position.GetValue(), Hearing));
    }
}

void SAudioSubsystem::ApplyGains() const
{
    for (const FVoice& Voice : Voices)
    {
        ApplyGain(Voice);
    }
}

int32 SAudioSubsystem::FindVoiceIndex(FSoundHandle Handle) const
{
    // The voices stay in the order they began, so their numbers rise
    int32 First = 0;
    int32 End = Voices.Num();
    while (First < End)
    {
        const int32 Middle = (First + End) / 2;
        if (Voices[Middle].Id < Handle.Id)
        {
            First = Middle + 1;
        }
        else
        {
            End = Middle;
        }
    }
    return First < Voices.Num() && Voices[First].Id == Handle.Id ? First : IndexNone;
}

SAudioSubsystem::FVoice* SAudioSubsystem::FindVoice(FSoundHandle Handle)
{
    const int32 Index = FindVoiceIndex(Handle);
    return Index == IndexNone ? nullptr : &Voices[Index];
}

void SAudioSubsystem::SetBusVolume(FStringView Bus, float Volume)
{
    BusVolumes.Add(FString(Bus), LMathLibrary::Clamp(Volume, 0.0f, 1.0f));
    ApplyGains();
}

float SAudioSubsystem::GetBusVolume(FStringView Bus) const
{
    const float* const Volume = BusVolumes.Find(Bus);
    return Volume != nullptr ? *Volume : 1.0f;
}

void SAudioSubsystem::SetMuted(bool bInMuted)
{
    bMuted = bInMuted;
    ApplyGains();
}

void SAudioSubsystem::SetBusMuted(FStringView Bus, bool bInMuted)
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

TArray<FPlayingSound> SAudioSubsystem::GetPlaying() const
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
            Sound.Pan = LAudioSpaceLibrary::GetPan(Listener, Position, Hearing);
            LAudioSpaceLibrary::GetSpeakerGains(Sound.Pan.GetValue(), Sides.X, Sides.Y);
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

void SAudioSubsystem::SetPosition(FSoundHandle Handle, FVector2 Position)
{
    FVoice* const Voice = FindVoice(Handle);
    if (Voice != nullptr && Voice->Position.IsSet())
    {
        Voice->Position = Position;
    }
}

void SAudioSubsystem::Stop(FSoundHandle Handle)
{
    const int32 Index = FindVoiceIndex(Handle);
    if (Index != IndexNone)
    {
        Release(Voices[Index]);
        Voices.RemoveAt(Index);
    }
}

void SAudioSubsystem::SetPaused(FSoundHandle Handle, bool bPaused)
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
        SDL_UnbindAudioStream(GetDeviceStream(*Voice));
    }
    else if (Voice->Stream != nullptr)
    {
        SDL_BindAudioStream(Device, GetDeviceStream(*Voice));
    }
}

void SAudioSubsystem::SetHeld(bool bInHeld)
{
    // Without a device, only Update moves the sounds
    if (Device == 0 || bHeld == bInHeld)
    {
        return;
    }
    bHeld = bInHeld;
    if (bHeld)
    {
        SDL_PauseAudioDevice(Device);
    }
    else
    {
        SDL_ResumeAudioDevice(Device);
    }
}

void SAudioSubsystem::StopAll()
{
    for (FVoice& Voice : Voices)
    {
        Release(Voice);
    }
    Voices.SetNum(0);
}

void SAudioSubsystem::SetVolume(FSoundHandle Handle, float Volume)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Volume = LMathLibrary::Clamp(Volume, 0.0f, 1.0f);
        ApplyGain(*Voice);
    }
}

void SAudioSubsystem::Seek(FSoundHandle Handle, float Time)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Elapsed = LMathLibrary::Clamp(Time, 0.0f, Voice->Sound->GetDuration());
        Voice->NextLook = 0.0f;
        FillStream(*Voice);
    }
}

void SAudioSubsystem::SetLoop(FSoundHandle Handle, bool bLoop)
{
    FVoice* const Voice = FindVoice(Handle);
    if (Voice != nullptr && Voice->bLoop != bLoop)
    {
        // The stream holds the copies of the old way, so it fills anew from here
        Voice->Elapsed = GetVoiceTime(*Voice);
        Voice->bLoop = bLoop;
        Voice->NextLook = 0.0f;
        FillStream(*Voice);
    }
}

TOptional<float> SAudioSubsystem::GetTime(FSoundHandle Handle) const
{
    const int32 Index = FindVoiceIndex(Handle);
    return Index == IndexNone ? TOptional<float>() : TOptional<float>(GetVoiceTime(Voices[Index]));
}

bool SAudioSubsystem::IsPlaying(FSoundHandle Handle) const
{
    return FindVoiceIndex(Handle) != IndexNone;
}

void SAudioSubsystem::SetMasterVolume(float Volume)
{
    MasterVolume = LMathLibrary::Clamp(Volume, 0.0f, 1.0f);
    ApplyGains();
}

void SAudioSubsystem::Update(float DeltaTime)
{
    // Starts what waited for its samples, refills loops when under one copy is left, follows the listener, and drops finished sounds
    for (int32 Index = Voices.Num() - 1; Index >= 0; --Index)
    {
        FVoice& Voice = Voices[Index];
        if (Voice.bPaused || !Voice.Sound->IsDecoded())
        {
            continue;
        }
        if (!Voice.bStarted && !StartVoice(Voice))
        {
            Voices.RemoveAt(Index);
            continue;
        }
        Voice.Elapsed += DeltaTime;
        bool bFinished = false;
        if (Voice.Stream != nullptr)
        {
            if (Voice.Position.IsSet())
            {
                ApplyGain(Voice);
            }

            // The device holds its thread up to answer, so it is asked only once the samples can run low
            if (Voice.Elapsed >= Voice.NextLook)
            {
                const int32 Queued = SDL_GetAudioStreamQueued(Voice.Stream);
                if (Voice.bLoop && Queued < static_cast<int32>(Voice.Sound->Samples->ByteCount))
                {
                    QueueSamples(Voice);
                }
                bFinished = !Voice.bLoop && Queued <= 0 && SDL_GetAudioStreamAvailable(Voice.Stream) <= 0;
                Voice.NextLook = GetNextLook(Voice);
            }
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
