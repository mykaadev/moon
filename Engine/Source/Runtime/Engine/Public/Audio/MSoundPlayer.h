#pragma once

#include "Audio/AudioTypes.h"
#include "Audio/MSound.h"
#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// Plays the sounds of a world, which its behaviors ask for by reference; it loads each sound
// once. The listener stands at the world's camera. Its sounds hold while the world is paused,
// and stop when the world goes
//
//     if (MSoundPlayer* const Sounds = GetWorld().GetSubsystem<MSoundPlayer>())
//     {
//         Sounds->Play(HitSound, {.Volume = 0.9f});
//     }
class MSoundPlayer final : public MSubsystem
{
public: // Functions
    /** Plays through Audio the sounds of Assets */
    MSoundPlayer(class MAudio& InAudio, class MAssetManager& InAssets);

    /** Stops the world's sounds */
    ~MSoundPlayer() override;

    MSoundPlayer(const MSoundPlayer&) = delete;
    MSoundPlayer& operator=(const MSoundPlayer&) = delete;

    /** Places the listener at the world's camera, and lets go of sounds that ended */
    void OnUpdate(MWorld& World, float DeltaTime) override;

    /** Starts Sound with Params; an invalid handle when the reference is empty or the sound cannot load */
    FSoundHandle Play(const TAssetRef<MSound>& Sound, const FSoundParams& Params = {});

    /** Starts Sound as a loop in Handle while bOn, and stops it when not */
    void SetLooping(FSoundHandle& Handle, const TAssetRef<MSound>& Sound, bool bOn, const FSoundParams& Params = {});

    /** Stops the sound of Handle */
    void Stop(FSoundHandle Handle);

    /** Holds every sound of the world, or lets them go on */
    void SetPaused(bool bInPaused);

    /** True while the world's sounds are held */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** Silences the world: stops its sounds, and starts none until unmuted */
    void SetMuted(bool bInMuted);

    /** True while the sound of Handle plays */
    [[nodiscard]] bool IsPlaying(FSoundHandle Handle) const;

private:
    /** The sound of Reference, loaded on first use; null when it cannot load */
    [[nodiscard]] TSharedPtr<MSound> Find(const TAssetRef<MSound>& Reference);

private: // Variables
    /** Plays the sounds */
    class MAudio& Audio;

    /** Loads the sounds */
    class MAssetManager& Assets;

    /** The sounds loaded so far, by asset id; null for one that failed */
    TMap<FAssetId, TSharedPtr<MSound>> Loaded;

    /** The sounds the world started that may still play */
    TArray<FSoundHandle> Playing;

    /** True while the world's sounds are held */
    bool bPaused = false;

    /** True while the world starts no sounds */
    bool bMuted = false;
};
