#include "Audio/MAudio.h"

#include "Audio/MSound.h"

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

FSoundHandle MAudio::Play(const TSharedPtr<MSound>& Sound, const FSoundParams& Params)
{
    if (!Sound.IsValid())
    {
        return {};
    }
    FVoice Voice{.Id = NextId++, .Sound = Sound, .Stream = nullptr, .Volume = FMath::Clamp(Params.Volume, 0.0f, 1.0f), .bLoop = Params.bLoop, .Elapsed = 0.0f};

    // A stream that turns the sound's format into the device's. A loop starts with two copies, so it never runs dry between frames
    if (Device != 0)
    {
        const SDL_AudioSpec Source{.format = static_cast<SDL_AudioFormat>(Sound->FormatCode), .channels = Sound->Channels, .freq = Sound->SampleRate};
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
        SDL_SetAudioStreamGain(Voice.Stream, Voice.Volume * MasterVolume);
        for (int32 Copy = 0; Copy < (Voice.bLoop ? 2 : 1); ++Copy)
        {
            SDL_PutAudioStreamData(Voice.Stream, Sound->Samples, static_cast<int>(Sound->ByteCount));
        }
        if (!Voice.bLoop)
        {
            SDL_FlushAudioStream(Voice.Stream);
        }
        SDL_BindAudioStream(Device, Voice.Stream);
    }
    FLog::Verbose(LogAudio, "Sound {} plays: {:.2f} s{}, at volume {:.2f}.", Voice.Id, Sound->GetDuration(), Voice.bLoop ? " in a loop" : "", Voice.Volume);
    const FSoundHandle Handle{.Id = Voice.Id};
    Voices.Add(MoveTemp(Voice));
    return Handle;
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
                SDL_SetAudioStreamGain(Voice.Stream, Voice.Volume * MasterVolume);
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
            SDL_SetAudioStreamGain(Voice.Stream, Voice.Volume * MasterVolume);
        }
    }
}

void MAudio::Update(float DeltaTime)
{
    // A loop gets another copy once less than one is left; a sound that played out goes
    for (int32 Index = Voices.Num() - 1; Index >= 0; --Index)
    {
        FVoice& Voice = Voices[Index];
        Voice.Elapsed += DeltaTime;
        bool bFinished = false;
        if (Voice.Stream != nullptr)
        {
            const int32 Queued = SDL_GetAudioStreamQueued(Voice.Stream);
            if (Voice.bLoop && Queued < static_cast<int32>(Voice.Sound->ByteCount))
            {
                SDL_PutAudioStreamData(Voice.Stream, Voice.Sound->Samples, static_cast<int>(Voice.Sound->ByteCount));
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
