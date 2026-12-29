#include "Audio/Subsystems/SAudioSubsystem.h"

#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Libraries/LAudioSpaceLibrary.h"
#include "Audio/Mixer/Objects/MSoundMixer.h"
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
    SDL_AudioSpec Output;
    if (!SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &Output, nullptr) || Output.freq <= 0)
    {
        Output.freq = 48000;
    }
    Output.format = SDL_AUDIO_F32;
    Output.channels = 2;
    const int32 Most = Settings != nullptr ? Settings->GetSettings<FAudioSettings>().MostVoices : FAudioSettings().MostVoices;
    Mixer = MakeUnique<MSoundMixer>(LMathLibrary::Clamp(Most, 1, 512), static_cast<float>(Output.freq));
    Stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &Output, &TakeSamples, Mixer.Get());
    if (Stream == nullptr || !SDL_ResumeAudioStreamDevice(Stream))
    {
        LLogLibrary::Info(LogAudio, "No audio device: {}. Sounds play silently.", SDL_GetError());
        SDL_DestroyAudioStream(Stream);
        Stream = nullptr;
        Mixer.Reset();
    }
}

void SDLCALL SAudioSubsystem::TakeSamples(void* Self, SDL_AudioStream* Target, int ByteCount, int)
{
    // Through a small buffer, as the audio thread must not wait for memory
    static constexpr int32 MostFrames = 512;
    static constexpr int32 FrameBytes = 2 * static_cast<int32>(sizeof(float));
    float Samples[MostFrames * 2];
    for (int32 Missing = (ByteCount + FrameBytes - 1) / FrameBytes; Missing > 0; Missing -= MostFrames)
    {
        const int32 Count = LMathLibrary::Min(Missing, MostFrames);
        static_cast<MSoundMixer*>(Self)->Mix(Samples, Count);
        SDL_PutAudioStreamData(Target, Samples, Count * FrameBytes);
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
    bHeadphones = Values.bHeadphones;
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
    // The device first, as its thread uses the mixer
    SDL_DestroyAudioStream(Stream);
    Stream = nullptr;
    Mixer.Reset();
    Voices.Clear();
    if (bSubsystemStarted)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        bSubsystemStarted = false;
    }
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
    if (const FStringView Problem = Sound->GetProblem(); !Problem.IsEmpty())
    {
        LLogLibrary::Warning(LogAudio, "{}", Problem);
        return {};
    }
    FVoice& Voice = Voices.Emplace();
    Voice.Id = NextId++;
    Voice.Sound = Sound;
    Voice.Params = Params;
    Voice.Params.Volume = LMathLibrary::Clamp(Params.Volume, 0.0f, 1.0f);
    (void)FindOrAddBus(Params.Bus);
    LLogLibrary::Verbose(LogAudio, "Sound {} plays: {:.2f} s{}, at volume {:.2f}, on {}.", Voice.Id, Sound->GetDuration(),
        Params.bLoop ? " in a loop" : "", Voice.Params.Volume, Params.Bus);
    FSoundHandle Handle;
    Handle.Id = Voice.Id;
    return Handle;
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

SAudioSubsystem::FBus& SAudioSubsystem::FindOrAddBus(FStringView Name)
{
    if (const FBus* const Found = FindBus(Name))
    {
        return const_cast<FBus&>(*Found);
    }
    if (Buses.Num() == MSoundMixer::MostBuses)
    {
        LLogLibrary::Warning(LogAudio, "There are more than {} buses, so '{}' is not heard on its own.", MSoundMixer::MostBuses, Name);
        return Buses.Last();
    }
    FBus& Bus = Buses.Emplace();
    Bus.Name = FString(Name);
    return Bus;
}

const SAudioSubsystem::FBus* SAudioSubsystem::FindBus(FStringView Name) const
{
    return Buses.FindByPredicate([Name](const FBus& Bus) { return Bus.Name == Name; });
}

void SAudioSubsystem::SetBusVolume(FStringView Bus, float Volume)
{
    FindOrAddBus(Bus).Volume = LMathLibrary::Clamp(Volume, 0.0f, 1.0f);
}

float SAudioSubsystem::GetBusVolume(FStringView Bus) const
{
    const FBus* const Found = FindBus(Bus);
    return Found != nullptr ? Found->Volume : 1.0f;
}

void SAudioSubsystem::SetMuted(bool bInMuted)
{
    bMuted = bInMuted;
}

void SAudioSubsystem::SetBusMuted(FStringView Bus, bool bInMuted)
{
    FindOrAddBus(Bus).bMuted = bInMuted;
}

bool SAudioSubsystem::IsBusMuted(FStringView Bus) const
{
    const FBus* const Found = FindBus(Bus);
    return Found != nullptr && Found->bMuted;
}

void SAudioSubsystem::SetBusEffects(FStringView Bus, const TArray<TAnyOf<FSoundEffect>>& Effects)
{
    FBus& Changed = FindOrAddBus(Bus);
    const FMixChain* const Before = Changed.Chain.Get();
    if (Before != nullptr ? Before->Effects == Effects : Effects.IsEmpty())
    {
        return;
    }

    // An effect whose values changed goes on with what it remembers, so an echo does not break off
    const float Rate = Mixer.IsValid() ? Mixer->GetRate() : 48000.0f;
    const TSharedPtr<FMixChain> Chain = MakeShared<FMixChain>();
    for (const TAnyOf<FSoundEffect>& Effect : Effects)
    {
        if (!Effect.IsSet())
        {
            continue;
        }
        const int32 Index = Chain->Effects.Num();
        const int32 Size = Effect.Get()->GetMemorySize(Rate);
        const bool bSame = Before != nullptr && Index < Before->Effects.Num() && Before->Effects[Index].GetStruct() == Effect.GetStruct()
            && Before->Memories[Index]->Num() == Size;
        Chain->Effects.Add(Effect);
        TSharedPtr<TArray<float>> Memory = bSame ? Before->Memories[Index] : MakeShared<TArray<float>>();
        Memory->SetNum(Size, 0.0f);
        Chain->Memories.Add(MoveTemp(Memory));
    }
    Changed.Chain = Chain->Effects.IsEmpty() ? nullptr : Chain;
}

float SAudioSubsystem::GetLength(const FVoice& Voice) const
{
    return Voice.Path.From.IsSet() ? Voice.Path.Length : LAudioSpaceLibrary::GetDistance(Listener, *Voice.Params.Place);
}

void SAudioSubsystem::Hear(FVoice& Voice, float DeltaTime) const
{
    const FBus* const Bus = FindBus(Voice.Params.Bus);
    Voice.Loudness = bMuted || Bus == nullptr || Bus->bMuted ? 0.0f : Voice.Params.Volume * Bus->Volume * MasterVolume;
    if (!Voice.Params.Place.IsSet())
    {
        return;
    }
    const float Length = GetLength(Voice);
    Voice.Loudness *= LAudioSpaceLibrary::GetAttenuation(Length, Voice.Params.Reach) * Voice.Path.Open;

    // What comes closer pushes its waves together. One that jumps is no fast car
    static constexpr float Fastest = 0.4f * LAudioSpaceLibrary::SoundSpeed;
    static constexpr float SettleSeconds = 0.08f;
    const float Speed = Voice.LastLength.IsSet() && DeltaTime > 0.0f ? (Voice.LastLength.GetValue() - Length) / DeltaTime : 0.0f;
    const float Closer = LMathLibrary::Abs(Speed) < Fastest ? Speed * Listener.Doppler : 0.0f;
    const float Wanted = LAudioSpaceLibrary::SoundSpeed / (LAudioSpaceLibrary::SoundSpeed - Closer);
    Voice.Doppler += (Wanted - Voice.Doppler) * (1.0f - LMathLibrary::Exp(-DeltaTime / SettleSeconds));
    Voice.LastLength = Length;
}

TArray<FPlayingSound> SAudioSubsystem::GetPlaying() const
{
    TArray<FPlayingSound> Playing;
    Playing.Reserve(Voices.Num());
    for (FVoice Voice : Voices)
    {
        Hear(Voice, 0.0f);
        FPlayingSound& Sound = Playing.Emplace();
        Sound.Handle.Id = Voice.Id;
        Sound.Asset = Voice.Sound->Asset;
        Sound.Bus = Voice.Params.Bus;
        Sound.Volume = Voice.Loudness;
        Sound.bLoop = Voice.Params.bLoop;
        FEarHearing Left;
        FEarHearing Right;
        if (Voice.Params.Place.IsSet())
        {
            const FVector Way = LAudioSpaceLibrary::GetWay(Listener, Voice.Path.From.Get(*Voice.Params.Place));
            Sound.Distance = LAudioSpaceLibrary::GetDistance(Listener, *Voice.Params.Place);
            Sound.Pan = Way.Y;
            LAudioSpaceLibrary::GetEars(Way, bHeadphones, Left, Right);
        }
        if (!Voice.bPaused && Sound.Volume > 0.0f)
        {
            const FVector2 Level = Voice.Sound->GetLevel(Voice.Time);
            Sound.Level = FVector2(Level.X * Left.Volume, Level.Y * Right.Volume) * Sound.Volume;
        }
    }
    return Playing;
}

void SAudioSubsystem::SetPlace(FSoundHandle Handle, const FVector& Place, const FSoundReach& Reach)
{
    FVoice* const Voice = FindVoice(Handle);
    if (Voice != nullptr && Voice->Params.Place.IsSet())
    {
        Voice->Params.Place = Place;
        Voice->Params.Reach = Reach;
    }
}

void SAudioSubsystem::SetPath(FSoundHandle Handle, FSoundPath Path)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Path = MoveTemp(Path);
    }
}

void SAudioSubsystem::Stop(FSoundHandle Handle)
{
    const int32 Index = FindVoiceIndex(Handle);
    if (Index != IndexNone)
    {
        Voices.RemoveAt(Index);
    }
}

void SAudioSubsystem::StopAll()
{
    Voices.Clear();
}

void SAudioSubsystem::SetPaused(FSoundHandle Handle, bool bPaused)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->bPaused = bPaused;
    }
}

void SAudioSubsystem::SetHeld(bool bInHeld)
{
    // Without a device, only Update moves the sounds
    if (Stream == nullptr || bHeld == bInHeld)
    {
        return;
    }
    bHeld = bInHeld;
    if (bHeld)
    {
        SDL_PauseAudioStreamDevice(Stream);
    }
    else
    {
        SDL_ResumeAudioStreamDevice(Stream);
    }
}

void SAudioSubsystem::SetVolume(FSoundHandle Handle, float Volume)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Params.Volume = LMathLibrary::Clamp(Volume, 0.0f, 1.0f);
    }
}

void SAudioSubsystem::SetPitch(FSoundHandle Handle, float Pitch)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Params.Pitch = Pitch;
    }
}

void SAudioSubsystem::Seek(FSoundHandle Handle, float Time)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Time = LMathLibrary::Clamp(Time, 0.0f, Voice->Sound->GetDuration());
        if (Voice->Place != IndexNone)
        {
            Voice->Serial = NextSerial++;
        }
    }
}

void SAudioSubsystem::SetLoop(FSoundHandle Handle, bool bLoop)
{
    if (FVoice* const Voice = FindVoice(Handle))
    {
        Voice->Params.bLoop = bLoop;
    }
}

TOptional<float> SAudioSubsystem::GetTime(FSoundHandle Handle) const
{
    const int32 Index = FindVoiceIndex(Handle);
    return Index == IndexNone ? TOptional<float>() : TOptional<float>(Voices[Index].Time);
}

bool SAudioSubsystem::IsPlaying(FSoundHandle Handle) const
{
    return FindVoiceIndex(Handle) != IndexNone;
}

void SAudioSubsystem::SetMasterVolume(float Volume)
{
    MasterVolume = LMathLibrary::Clamp(Volume, 0.0f, 1.0f);
}

void SAudioSubsystem::Update(float DeltaTime)
{
    ENGINE_TRACE_SCOPE("Audio.Update");
    for (int32 Index = Voices.Num() - 1; Index >= 0; --Index)
    {
        FVoice& Voice = Voices[Index];
        if (Voice.bPaused || !Voice.Sound->IsDecoded())
        {
            continue;
        }
        if (!Voice.bStarted)
        {
            if (const FStringView Problem = Voice.Sound->GetProblem(); !Problem.IsEmpty())
            {
                LLogLibrary::Warning(LogAudio, "{}", Problem);
                Voices.RemoveAt(Index);
                continue;
            }
            Voice.bStarted = true;
        }

        // The mixer knows where its sounds are. The others go on in silence, by the clock
        const float Duration = Voice.Sound->GetDuration();
        const float Before = Voice.Time;
        bool bOver = false;
        if (Voice.Place != IndexNone)
        {
            const MSoundMixer::FProgress Now = Mixer->GetProgress(Voice.Place);
            bOver = Now.Serial == Voice.Serial && Now.Time < 0.0f;
            Voice.Time = Now.Serial == Voice.Serial && !bOver ? Now.Time : Voice.Time;
        }
        else if (!bHeld)
        {
            Voice.Time += DeltaTime * Voice.Params.Pitch;
            if (Voice.Params.bLoop && Duration > 0.0f)
            {
                Voice.Time -= LMathLibrary::Floor(Voice.Time / Duration) * Duration;
            }
            bOver = !Voice.Params.bLoop && Voice.Time >= Duration;
        }
        Voice.bRises = Voice.Place == IndexNone && Before > 0.0f;
        if (bOver)
        {
            Voices.RemoveAt(Index);
            continue;
        }
        Hear(Voice, DeltaTime);
    }
    if (Mixer.IsValid())
    {
        SharePlaces();
        Show();
    }
}

void SAudioSubsystem::SharePlaces()
{
    // The loudest get one. A little more for those that have one already, so that two do not take turns
    static constexpr float Softest = 0.0005f;
    static constexpr float KeepShare = 1.25f;
    struct FWish final
    {
        int32 Voice = 0;
        float Loudness = 0.0f;
    };
    TArray<FWish> Wishes;
    for (int32 Index = 0; Index < Voices.Num(); ++Index)
    {
        const FVoice& Voice = Voices[Index];
        const bool bHas = Voice.Place != IndexNone;
        if (Voice.bStarted && !(Voice.bPaused && !bHas) && Voice.Loudness > Softest)
        {
            Wishes.Emplace(Index, Voice.Loudness * (bHas ? KeepShare : 1.0f));
        }
    }
    if (const int32 Most = Mixer->GetPlaceCount(); Wishes.Num() > Most)
    {
        Wishes.Sort([](const FWish& A, const FWish& B) { return A.Loudness > B.Loudness; });
        Wishes.SetNum(Most);
    }
    TArray<uint8> Wanted;
    Wanted.SetNum(Voices.Num(), 0);
    for (const FWish& Wish : Wishes)
    {
        Wanted[Wish.Voice] = 1;
    }
    for (int32 Index = 0; Index < Voices.Num(); ++Index)
    {
        Voices[Index].Place = Wanted[Index] != 0 ? Voices[Index].Place : IndexNone;
    }

    // Where a sound still falls silent, the next one waits a frame
    int32 Free = 0;
    for (int32 Index = 0; Index < Voices.Num(); ++Index)
    {
        FVoice& Voice = Voices[Index];
        if (Voice.Place != IndexNone || Wanted[Index] == 0)
        {
            continue;
        }
        while (Free < Mixer->GetPlaceCount() && !Mixer->IsFree(Free))
        {
            ++Free;
        }
        if (Free == Mixer->GetPlaceCount())
        {
            return;
        }
        Voice.Place = Free++;
        Voice.Serial = NextSerial++;
    }
}

void SAudioSubsystem::Write(const FVoice& Voice, FMixVoice& Out) const
{
    const ASoundAsset& Sound = *Voice.Sound;
    const FSoundParams& Params = Voice.Params;
    Out.Serial = Voice.Serial;
    Out.Samples = Sound.Samples->Data;
    Out.Frames = Sound.Samples->Frames;
    Out.Channels = Sound.Channels;
    Out.Rate = static_cast<float>(Sound.SampleRate);
    Out.Keeper = Voice.Sound;
    Out.Start = Voice.Time;
    Out.bRises = Voice.bRises;
    Out.Pitch = LMathLibrary::Clamp(Params.Pitch * Voice.Doppler, 0.05f, 8.0f);
    Out.bLoop = Params.bLoop;
    Out.bPaused = Voice.bPaused;
    Out.bPlaced = Params.Place.IsSet();
    Out.Bus = static_cast<int32>(FindBus(Params.Bus) - Buses.GetData());
    if (!Out.bPlaced)
    {
        Out.Ears[0].Left = Params.Volume;
        Out.Ears[1].Right = Params.Volume;
        return;
    }

    // The bus and the master have volumes of their own, so only what belongs to the sound is in these
    const float Length = GetLength(Voice);
    const float Loud = Params.Volume * LAudioSpaceLibrary::GetAttenuation(Length, Params.Reach);
    FEarHearing Left;
    FEarHearing Right;
    LAudioSpaceLibrary::GetEars(LAudioSpaceLibrary::GetWay(Listener, Voice.Path.From.Get(*Params.Place)), bHeadphones, Left, Right);
    Out.Ears[0] = FMixPath(Left.Delay, Loud * Voice.Path.Open * Left.Volume, 0.0f, LMathLibrary::Min(Left.Cutoff, Voice.Path.Cutoff));
    Out.Ears[1] = FMixPath(Right.Delay, 0.0f, Loud * Voice.Path.Open * Right.Volume, LMathLibrary::Min(Right.Cutoff, Voice.Path.Cutoff));
    for (int32 Index = 0; Index < LMathLibrary::Min(Voice.Path.Bounces.Num(), FMixVoice::MostBounces); ++Index)
    {
        // Walls keep some of the high tones
        static constexpr float WallCutoff = 7000.0f;
        const FSoundBounce& Bounce = Voice.Path.Bounces[Index];
        const float Way = LAudioSpaceLibrary::GetDistance(Listener, Bounce.From);
        const float Volume = Params.Volume * LAudioSpaceLibrary::GetAttenuation(Way, Params.Reach) * Bounce.Strength;
        const float Delay = (Way - Length) / LAudioSpaceLibrary::SoundSpeed;
        if (Volume > 0.0f && Delay > 0.0f && Delay < MSoundMixer::LongestBounce)
        {
            LAudioSpaceLibrary::GetEars(LAudioSpaceLibrary::GetWay(Listener, Bounce.From), false, Left, Right);
            Out.Bounces[Index] = FMixPath(Delay, Volume * Left.Volume, Volume * Right.Volume, LMathLibrary::Min(WallCutoff, Left.Cutoff));
        }
    }

    // A room is filled evenly, so far sounds ring in it almost as loud as close ones
    Out.Room = Params.Volume * LMathLibrary::Sqrt(LAudioSpaceLibrary::GetAttenuation(Length, Params.Reach)) * LMathLibrary::Lerp(0.3f, 1.0f, Voice.Path.Open);
}

void SAudioSubsystem::Show()
{
    FMixFrame& Frame = Mixer->GetNext();
    for (int32 Place = 0; Place < Mixer->GetPlaceCount(); ++Place)
    {
        Frame.Voices[Place] = FMixVoice();
    }
    for (const FVoice& Voice : Voices)
    {
        if (Voice.Place != IndexNone)
        {
            Write(Voice, Frame.Voices[Voice.Place]);
        }
    }
    Frame.Buses.SetNum(Buses.Num());
    for (int32 Index = 0; Index < Buses.Num(); ++Index)
    {
        Frame.Buses[Index].Volume = Buses[Index].bMuted ? 0.0f : Buses[Index].Volume;
        Frame.Buses[Index].Chain = Buses[Index].Chain;
    }
    Frame.Decay = LMathLibrary::Clamp(Room.Decay, 0.1f, 20.0f);
    Frame.Brightness = Room.Brightness;
    Frame.RoomVolume = Room.Amount;
    for (int32 Index = 0; Index < FMixFrame::MostEchoes; ++Index)
    {
        Frame.Echoes[Index] = FMixPath();
        if (Index < Room.Echoes.Num())
        {
            // There and back again, and softer the farther it goes
            const FSoundEcho& Echo = Room.Echoes[Index];
            FEarHearing Left;
            FEarHearing Right;
            LAudioSpaceLibrary::GetEars(LAudioSpaceLibrary::GetWay(Listener, Echo.From), false, Left, Right);
            const float Delay = 2.0f * LAudioSpaceLibrary::GetDistance(Listener, Echo.From) / LAudioSpaceLibrary::SoundSpeed;
            const float Volume = Delay < MSoundMixer::LongestEcho ? Echo.Strength : 0.0f;
            Frame.Echoes[Index] = FMixPath(Delay, Volume * Left.Volume, Volume * Right.Volume, 3000.0f);
        }
    }
    Frame.Volume = bMuted ? 0.0f : MasterVolume;
    Mixer->Show();
}
