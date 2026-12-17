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

    // A stream that turns the samples' format into the device's. A loop starts with two copies, so it never runs dry
    // between frames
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
