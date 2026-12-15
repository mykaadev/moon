#pragma once

#include "Audio/AudioTypes.h"
#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// Plays the sounds of a world, which its behaviors name as sound cues; it loads each sound
// once. The listener stands at the world's camera. Its sounds hold while the world is paused,
// and stop when the world goes. It plays through the audio of its world's session; a world
// without the session's audio plays nothing
//
//     if (MSoundPlayer* const Sounds = GetWorld().FindSubsystem<MSoundPlayer>())
//     {
//         Sounds->Play(HitSound);
//     }
class MSoundPlayer final : public MSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which every world then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A player that plays nothing until Initialize */
    MSoundPlayer() = default;

    /** Finds the session's audio, which plays the sounds, and its assets, which hold their files; without both, it plays nothing */
    void Initialize(class MSession& Session) override;

    /** Stops the world's sounds */
    ~MSoundPlayer() override;

    MSoundPlayer(const MSoundPlayer&) = delete;
    MSoundPlayer& operator=(const MSoundPlayer&) = delete;

    /** Places the listener at the world's camera, and lets go of sounds that ended */
    void OnUpdate(MWorld& World, float DeltaTime) override;

    /** Starts Cue, at Position when set, at its volume times VolumeScale; an invalid handle when it has no sound or the
     *  sound cannot load */
    FSoundHandle Play(const FSoundCue& Cue, TOptional<FVector2> Position = {}, float VolumeScale = 1.0f);

    /** Starts Cue as a loop in Handle while bOn, and stops it when not */
    void SetLooping(FSoundHandle& Handle, const FSoundCue& Cue, bool bOn);

    /** Stops the sound of Handle */
    void Stop(FSoundHandle Handle);

    /** Holds every sound of the world while the game holds, and lets them go on with it */
    void OnPaused(bool bInPaused) override;

    /** True while the world's sounds are held */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** Silences the world: stops its sounds, and starts none until unmuted */
    void SetMuted(bool bInMuted);

    /** True while the sound of Handle plays */
    [[nodiscard]] bool IsPlaying(FSoundHandle Handle) const;

private:
    /** Starts Cue's sound with Params, held while the world is paused */
    FSoundHandle Start(const FSoundCue& Cue, const FSoundParams& Params);

    /** Stops every sound the world started */
    void StopAll();

    /** The sound of Reference, loaded on first use; null when it cannot load */
    [[nodiscard]] TSharedPtr<MSound> FindSound(const TAssetRef<MSound>& Reference);

private: // Variables
    /** Plays the sounds; null when the session has no audio or assets */
    class MAudio* Audio = nullptr;

    /** Finds the sounds' files; null when the session has none */
    const class MAssetRegistry* Assets = nullptr;

    /** Keeps the world's sounds alive between plays; the audio's cache decides which version is current */
    TMap<FAssetId, TSharedPtr<MSound>> Loaded;

    /** The sounds the world started that may still play */
    TArray<FSoundHandle> Playing;

    /** True while the world's sounds are held */
    bool bPaused = false;

    /** True while the world starts no sounds */
    bool bMuted = false;
};
