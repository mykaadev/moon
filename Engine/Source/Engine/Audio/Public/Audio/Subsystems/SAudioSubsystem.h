#pragma once

#include "Assets/Types/TAssetStore.h"
#include "Audio/Effects/Types/FSoundEffect.h"
#include "Audio/Types/AudioTypes.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Loads and plays sounds on the default device; without one, sounds still run silently
class SAudioSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the audio with Types as a subsystem of the session, run after each frame's world */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Makes the audio of this program run on a device that nobody hears; call it before Initialize */
    static void PlayUnheard();

    /** An audio that plays silently until Initialize opens the device */
    SAudioSubsystem();

    /** Stops every sound and closes the device */
    ~SAudioSubsystem() override;

    SAudioSubsystem(const SAudioSubsystem&) = delete;
    SAudioSubsystem& operator=(const SAudioSubsystem&) = delete;

    /** Opens the default audio device and takes the volumes from settings */
    void Initialize(class MSession& Session) override;

    /** Takes the volumes again after a setting of FAudioSettings changed */
    void OnSettingsChanged(const struct FStructInfo& Struct) override;

    /** Stops every sound and closes the device */
    void Deinitialize() override;

    /** Says anew how each sound is heard, and drops finished ones */
    void OnFrame(float DeltaTime) override;

    /** Holds every sound where it is while the program is away, as loops need frames to go on */
    void OnAway(bool bAway) override;

    /** The sound asset Id of Assets, loaded once while anything still holds it; a long .ogg file decodes on a worker afterwards */
    [[nodiscard]] TResult<TSharedPtr<class ASoundAsset>> LoadSound(const MAssetRegistry& Assets, FAssetId Id);

    /** Starts Sound with Params, as soon as it is decoded, and returns its handle; an invalid handle when it is null or damaged */
    FSoundHandle Play(const TSharedPtr<class ASoundAsset>& Sound, const FSoundParams& Params = {});

    /** Stops the sound of Handle at once */
    void Stop(FSoundHandle Handle);

    /** Stops every sound at once */
    void StopAll();

    /** Holds the sound of Handle where it is, or lets it go on */
    void SetPaused(FSoundHandle Handle, bool bPaused);

    /** Changes how loud the sound of Handle plays, from 0 to 1 */
    void SetVolume(FSoundHandle Handle, float Volume);

    /** Changes how fast, and so how high, the sound of Handle plays: 1 as recorded */
    void SetPitch(FSoundHandle Handle, float Pitch);

    /** Makes the sound of Handle go on from Time, in seconds from its start */
    void Seek(FSoundHandle Handle, float Time);

    /** Makes the sound of Handle repeat, or end after this time */
    void SetLoop(FSoundHandle Handle, bool bLoop);

    /** Where the sound of Handle is, in seconds from its start; unset when it does not play */
    [[nodiscard]] TOptional<float> GetTime(FSoundHandle Handle) const;

    /** True while the sound of Handle plays */
    [[nodiscard]] bool IsPlaying(FSoundHandle Handle) const;

    /** How many sounds play now */
    [[nodiscard]] int32 GetPlayingCount() const { return Voices.Num(); }

    /** Every sound that plays, in the order they started; it reads samples, so only a tool asks */
    [[nodiscard]] TArray<FPlayingSound> GetPlaying() const;

    /** Sets how loud every sound plays, from 0 to 1, on top of each sound's own volume */
    void SetMasterVolume(float Volume);

    /** How loud every sound plays, from 0 to 1 */
    [[nodiscard]] float GetMasterVolume() const { return MasterVolume; }

    /** Sets how loud the sounds of the bus Bus play, from 0 to 1, such as "Music" */
    void SetBusVolume(FStringView Bus, float Volume);

    /** How loud the bus Bus plays; 1 for a bus never set */
    [[nodiscard]] float GetBusVolume(FStringView Bus) const;

    /** Silences every sound, or lets them be heard; the volumes stay as they are */
    void SetMuted(bool bInMuted);

    /** True while every sound is silenced */
    [[nodiscard]] bool IsMuted() const { return bMuted; }

    /** Silences the sounds of the bus Bus, or lets them be heard; its volume stays as it is */
    void SetBusMuted(FStringView Bus, bool bInMuted);

    /** True while the bus Bus is silenced */
    [[nodiscard]] bool IsBusMuted(FStringView Bus) const;

    /** Gives the bus Bus the effects that all of its sounds go through, in their order; an empty list for none */
    void SetBusEffects(FStringView Bus, const TArray<TAnyOf<FSoundEffect>>& Effects);

    /** Places the ears, such as at the camera */
    void SetListener(const FSoundListener& InListener) { Listener = InListener; }

    /** Where the ears are */
    [[nodiscard]] const FSoundListener& GetListener() const { return Listener; }

    /** Says how the place around the listener rings */
    void SetRoom(const FSoundRoom& InRoom) { Room = InRoom; }

    /** Moves the placed sound Handle, and changes how far it carries */
    void SetPlace(FSoundHandle Handle, const FVector& Place, const FSoundReach& Reach);

    /** Says how the placed sound Handle comes to the ears */
    void SetPath(FSoundHandle Handle, FSoundPath Path);

    /** True when sounds reach an audio device; false when they play silently */
    [[nodiscard]] bool HasDevice() const { return Stream != nullptr; }

    /** Lets the sounds go on, DeltaTime seconds of real time on, and says anew how each is heard */
    void Update(float DeltaTime);

private: // Types
    /** A sound that plays */
    struct FVoice final
    {
        /** Its handle's number */
        uint32 Id = 0;

        /** The sound and how it plays */
        TSharedPtr<class ASoundAsset> Sound;
        FSoundParams Params;

        /** How it comes to the ears */
        FSoundPath Path;

        /** True while it is held */
        bool bPaused = false;

        /** False while it waits for its sound to be decoded */
        bool bStarted = false;

        /** Where it is, in seconds from its start */
        float Time = 0.0f;

        /** Its place in the mixer, or IndexNone while nobody hears it, and the number of its last start or jump there */
        int32 Place = IndexNone;
        uint32 Serial = 0;

        /** True when it goes on from its middle, so that it rises softly */
        bool bRises = false;

        /** How loud it is now, with every volume in it, before the ears */
        float Loudness = 0.0f;

        /** How long its way to the ears was in the last frame, in centimeters, and what that does to its tone */
        TOptional<float> LastLength;
        float Doppler = 1.0f;
    };

    /** A bus and what it does to its sounds */
    struct FBus final
    {
        FString Name;
        float Volume = 1.0f;
        bool bMuted = false;
        TSharedPtr<struct FMixChain> Chain;
    };

private: // Functions
    /** Sets the master and bus volumes from the session's FAudioSettings */
    void ApplySettings();

    /** Stops every sound, closes the device and stops SDL's audio when this object started it */
    void Close();

    /** Runs on the audio thread: gives Target the next ByteCount bytes of the mixer Self */
    static void TakeSamples(void* Self, struct SDL_AudioStream* Target, int ByteCount, int TotalByteCount);

    /** The bus Name, made when there is none yet */
    FBus& FindOrAddBus(FStringView Name);

    /** The bus Name, or null */
    [[nodiscard]] const FBus* FindBus(FStringView Name) const;

    /** The length of the way of Voice to the ears, in centimeters */
    [[nodiscard]] float GetLength(const FVoice& Voice) const;

    /** Finds how loud Voice is now, and how its movement changes its tone */
    void Hear(FVoice& Voice, float DeltaTime) const;

    /** Gives the loudest voices a place in the mixer, and takes it from others */
    void SharePlaces();

    /** Tells the mixer what to play from now on */
    void Show();

    /** Writes Voice into Out, as the mixer should play it */
    void Write(const FVoice& Voice, struct FMixVoice& Out) const;

    /** The index of the playing sound of Handle, or IndexNone */
    [[nodiscard]] int32 FindVoiceIndex(FSoundHandle Handle) const;

    /** The playing sound of Handle, or null */
    [[nodiscard]] FVoice* FindVoice(FSoundHandle Handle);

private: // Variables
    /** The stream that brings the mixer's samples to the device; null without one */
    struct SDL_AudioStream* Stream = nullptr;

    /** What makes the samples; null without a device */
    TUniquePtr<class MSoundMixer> Mixer;

    /** True when this object started SDL's audio, so it stops it */
    bool bSubsystemStarted = false;

    /** True while the device takes no samples, so every sound stays where it is */
    bool bHeld = false;

    /** The sounds that play, in the order they started */
    TArray<FVoice> Voices;

    /** The number of the next sound, and of the next start of one */
    uint32 NextId = 1;
    uint32 NextSerial = 1;

    /** How loud every sound plays */
    float MasterVolume = 1.0f;

    /** True while every sound is silenced */
    bool bMuted = false;

    /** The buses, each at its place in the mixer */
    TArray<FBus> Buses;

    /** Decodes long files, or null to decode them while they load */
    class MJobSystem* Jobs = nullptr;

    /** The session's settings, which hold FAudioSettings; null without settings or before Initialize */
    const class MSettingRegistry* Settings = nullptr;

    /** Loaded sounds, by asset */
    TAssetStore<TWeakPtr<class ASoundAsset>> Sounds;

    /** Whose ears hear, with headphones or not, and what is around them */
    FSoundListener Listener;
    bool bHeadphones = false;
    FSoundRoom Room;
};
