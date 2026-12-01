#pragma once

#include "CoreMinimal.h"

class MSound;

// A sound that plays, to change or stop it. It stays safe after the sound ends: the calls that
// take it then do nothing
struct FSoundHandle final
{
    /** The playing sound's number; 0 for none */
    uint32 Id = 0;

    /** False for a handle that names no sound */
    [[nodiscard]] bool IsValid() const { return Id != 0; }
};

// How a sound plays
struct FSoundParams final
{
    /** How loud, from 0 (silent) to 1 (as recorded) */
    float Volume = 1.0f;

    /** True to play the sound again and again until it is stopped */
    bool bLoop = false;
};

// Plays sounds through the computer's default audio device. Any number of sounds play at once,
// each at its own volume, once or in a loop, and all of them at the master volume. Without an
// audio device, the sounds still start and end on time, silently, so a game behaves the same.
// The application owns it, calls Update every frame, and stops every sound when its world is
// replaced
//
//     MAudio& Audio = Application.GetAudio();
//     Audio.Play(HitSound, {.Volume = 0.8f});
//     const FSoundHandle Engine = Audio.Play(EngineSound, {.Volume = 0.5f, .bLoop = true});
//     Audio.Stop(Engine);
//
// Owner of:   the audio device and the sounds that play
// Writes:     Play, Stop, StopAll, SetVolume, SetMasterVolume, Update
// Reads:      IsPlaying, GetPlayingCount, GetMasterVolume, HasDevice
// Events:     none
// Uses:       SDL's audio
// Saved:      nothing; the master volume is the setting audio.Volume
class MAudio final
{
public: // Functions
    /** Opens the default audio device; without one, the audio plays silently */
    [[nodiscard]] static TUniquePtr<MAudio> Create();

    /** Stops every sound and closes the device */
    ~MAudio();

    MAudio(const MAudio&) = delete;
    MAudio& operator=(const MAudio&) = delete;

    /** Starts Sound with Params, and returns its handle; an invalid handle when Sound is null */
    FSoundHandle Play(const TSharedPtr<MSound>& Sound, const FSoundParams& Params = {});

    /** Stops the sound of Handle at once */
    void Stop(FSoundHandle Handle);

    /** Stops every sound at once */
    void StopAll();

    /** Changes how loud the sound of Handle plays, from 0 to 1 */
    void SetVolume(FSoundHandle Handle, float Volume);

    /** True while the sound of Handle plays */
    [[nodiscard]] bool IsPlaying(FSoundHandle Handle) const;

    /** How many sounds play now */
    [[nodiscard]] int32 GetPlayingCount() const { return Voices.Num(); }

    /** Sets how loud every sound plays, from 0 to 1, on top of each sound's own volume */
    void SetMasterVolume(float Volume);

    /** How loud every sound plays, from 0 to 1 */
    [[nodiscard]] float GetMasterVolume() const { return MasterVolume; }

    /** True when sounds reach an audio device; false when they play silently */
    [[nodiscard]] bool HasDevice() const { return Device != 0; }

    /** Keeps the loops going and lets finished sounds go; the application calls it every frame, with the frame's real time */
    void Update(float DeltaTime);

private: // Types
    /** A sound that plays */
    struct FVoice
    {
        /** Its handle's number */
        uint32 Id = 0;

        /** The sound */
        TSharedPtr<MSound> Sound;

        /** The stream that carries it to the device, or null without a device */
        struct SDL_AudioStream* Stream = nullptr;

        /** Its own volume */
        float Volume = 1.0f;

        /** True while it loops */
        bool bLoop = false;

        /** Seconds since it started, for a sound without a device */
        float Elapsed = 0.0f;
    };

private:
    /** An audio with the device Device, 0 for none */
    explicit MAudio(uint32 InDevice, bool bInSubsystemStarted);

    /** Ends Voice's stream */
    static void Release(FVoice& Voice);

private: // Variables
    /** The audio device, or 0 without one */
    uint32 Device = 0;

    /** True when this object started SDL's audio, so it stops it */
    bool bSubsystemStarted = false;

    /** The sounds that play, in the order they started */
    TArray<FVoice> Voices;

    /** The number of the next sound */
    uint32 NextId = 1;

    /** How loud every sound plays */
    float MasterVolume = 1.0f;
};
