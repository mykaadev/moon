#pragma once

#include "Assets/Types/TAssetStore.h"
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

    /** Keeps loops going and drops finished sounds */
    void OnFrame(float DeltaTime) override;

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

    /** Holds every sound where it is while the application runs no frames, or lets them go on */
    void SetHeld(bool bInHeld);

    /** Changes how loud the sound of Handle plays, from 0 to 1 */
    void SetVolume(FSoundHandle Handle, float Volume);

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
    [[nodiscard]] bool IsBusMuted(FStringView Bus) const { return MutedBuses.Contains(Bus); }

    /** Places the listener in centimeters on the scene's plane, such as at the camera */
    void SetListener(FVector2 Position) { Listener = Position; }

    /** Sets how far placed sounds carry */
    void SetHearing(const FAudioHearing& InHearing) { Hearing = InHearing; }

    /** Moves the placed sound Handle */
    void SetPosition(FSoundHandle Handle, FVector2 Position);

    /** True when sounds reach an audio device; false when they play silently */
    [[nodiscard]] bool HasDevice() const { return Device != 0; }

    /** Keeps the loops going and lets finished sounds go, DeltaTime seconds of real time on */
    void Update(float DeltaTime);

private: // Types
    /** A sound that plays */
    struct FVoice
    {
        /** Its handle's number */
        uint32 Id = 0;

        /** The sound */
        TSharedPtr<class ASoundAsset> Sound;

        /** The stream that holds its samples, or null without a device */
        struct SDL_AudioStream* Stream = nullptr;

        /** For a placed sound, what carries Stream to the device on the sound's side; null when Stream goes there itself */
        TUniquePtr<class MPannedStream> Panned;

        /** Its own volume */
        float Volume = 1.0f;

        /** The bus it follows */
        FString Bus;

        /** Where it sounds, or unset for a sound with no place */
        TOptional<FVector2> Position;

        /** True while it loops */
        bool bLoop = false;

        /** True while it is held */
        bool bPaused = false;

        /** False while it waits for its sound to be decoded */
        bool bStarted = false;

        /** Seconds it has played since its start; a loop counts on */
        float Elapsed = 0.0f;

        /** What Elapsed is when the device is next asked how much it has left */
        float NextLook = 0.0f;
    };

private:
    /** Sets the master and bus volumes from the session's FAudioSettings */
    void ApplySettings();

    /** Stops every sound, closes the device and stops SDL's audio when this object started it */
    void Close();

    /** Puts Voice's decoded sound on the device, when there is one; false after a warning when it cannot play */
    [[nodiscard]] bool StartVoice(FVoice& Voice);

    /** Ends Voice's streams */
    static void Release(FVoice& Voice);

    /** The stream of Voice that goes on the device; null without a device */
    [[nodiscard]] static struct SDL_AudioStream* GetDeviceStream(const FVoice& Voice);

    /** Queues one copy of Voice's samples on its stream, from From seconds on */
    static void QueueSamples(const FVoice& Voice, float From = 0.0f);

    /** Queues Voice's samples anew from where it is, and one more copy for a loop */
    static void FillStream(const FVoice& Voice);

    /** Where Voice is, in seconds from its start */
    [[nodiscard]] static float GetVoiceTime(const FVoice& Voice);

    /** What Elapsed is when the samples of Voice, asked for just now, can next run low or out */
    [[nodiscard]] static float GetNextLook(const FVoice& Voice);

    /** The gain of Voice's stream */
    [[nodiscard]] float GetGain(const FVoice& Voice) const;

    /** Sets Voice's stream to its gain and side now, when it has a stream */
    void ApplyGain(const FVoice& Voice) const;

    /** Sets every stream to its gain and side now, after a bus or the master volume changed */
    void ApplyGains() const;

    /** The index of the playing sound of Handle, or IndexNone */
    [[nodiscard]] int32 FindVoiceIndex(FSoundHandle Handle) const;

    /** The playing sound of Handle, or null */
    [[nodiscard]] FVoice* FindVoice(FSoundHandle Handle);

private: // Variables
    /** The audio device, or 0 without one */
    uint32 Device = 0;

    /** True when this object started SDL's audio, so it stops it */
    bool bSubsystemStarted = false;

    /** True while the device takes no samples, so every sound stays where it is */
    bool bHeld = false;

    /** The sounds that play, in the order they started */
    TArray<FVoice> Voices;

    /** The number of the next sound */
    uint32 NextId = 1;

    /** How loud every sound plays */
    float MasterVolume = 1.0f;

    /** The volume of each bus that was set, by name */
    TMap<FString, float> BusVolumes;

    /** True while every sound is silenced */
    bool bMuted = false;

    /** The buses that are silenced */
    TArray<FString> MutedBuses;

    /** Decodes long files, or null to decode them while they load */
    class MJobSystem* Jobs = nullptr;

    /** The session's settings, which hold FAudioSettings; null without settings or before Initialize */
    const class MSettingRegistry* Settings = nullptr;

    /** Loaded sounds, by asset */
    TAssetStore<TWeakPtr<class ASoundAsset>> Sounds;

    /** Where placed sounds are heard from */
    FVector2 Listener;

    /** How far placed sounds carry */
    FAudioHearing Hearing;
};
