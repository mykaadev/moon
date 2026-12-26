#pragma once

#include "Audio/Types/AudioTypes.h"
#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Plays a world's sounds through its session's audio; plays nothing without that audio
class SSoundPlayerSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which every world then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A player that plays nothing until Initialize */
    SSoundPlayerSubsystem() = default;

    /** Finds the session's audio and assets; plays nothing without both */
    void Initialize(class MSession& Session) override;

    /** Stops the world's sounds */
    ~SSoundPlayerSubsystem() override;

    SSoundPlayerSubsystem(const SSoundPlayerSubsystem&) = delete;
    SSoundPlayerSubsystem& operator=(const SSoundPlayerSubsystem&) = delete;

    /** Places the listener at the world's camera, and lets go of sounds that ended */
    void OnUpdate(MWorld& World, float DeltaTime) override;

    /** Starts Cue at Position when set; an invalid handle when it has no sound or fails to load */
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

    /** The sound of Reference, loaded on first use; null when it cannot load, which the log says once until its file changes */
    [[nodiscard]] TSharedPtr<ASoundAsset> FindSound(const TAssetRef<ASoundAsset>& Reference);

private: // Variables
    /** Plays the sounds; null when the session has no audio or assets */
    class SAudioSubsystem* Audio = nullptr;

    /** Finds the sounds' files; null when the session has none */
    const class MAssetRegistry* Assets = nullptr;

    /** Keeps the world's sounds alive between plays */
    TMap<FAssetId, TSharedPtr<ASoundAsset>> Loaded;

    /** The sounds that could not load, not tried again until their files change */
    TSet<FAssetId> Failed;

    /** The registry's change count when Failed was last looked through */
    uint64 SeenChanges = 0;

    /** The sounds the world started that may still play */
    TArray<FSoundHandle> Playing;

    /** True while the world's sounds are held */
    bool bPaused = false;

    /** True while the world starts no sounds */
    bool bMuted = false;
};
