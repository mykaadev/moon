#pragma once

#include "Assets/Types/TAssetStore.h"
#include "Audio/Components/CSoundComponent.h"
#include "Audio/Types/AudioTypes.h"
#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FRandomStream.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/TEntityFollower.h"

// Plays a world's sounds through its session's audio, as the listener of the world hears them; plays nothing without that audio
class SSoundPlayerSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which every world then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Adds what the debug drawing shows of the sounds */
    static void RegisterCategory(class MDebugCategoryRegistry& Categories);

    /** A player that plays nothing until Initialize */
    SSoundPlayerSubsystem();

    /** Finds the session's audio and assets; plays nothing without both */
    void Initialize(class MSession& Session) override;

    /** Stops the world's sounds */
    ~SSoundPlayerSubsystem() override;

    SSoundPlayerSubsystem(const SSoundPlayerSubsystem&) = delete;
    SSoundPlayerSubsystem& operator=(const SSoundPlayerSubsystem&) = delete;

    /** Places the listener, brings the sounds of the entities and their ways to it up to date, and lets go of sounds that ended */
    void OnUpdate(MWorld& World, float DeltaTime) override;

    /** The places of the sounds move with the world */
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;

    /** Shows how far the sounds carry, their ways to the listener and what the listener has around it */
    void AddDebugShapes(MWorld& World, const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** Starts Cue at Place, or without one everywhere; an invalid handle when it has no sound or fails to load */
    FSoundHandle Play(const FSoundCue& Cue, TOptional<FVector> Place = {}, float VolumeScale = 1.0f);

    /** Starts Cue where Entity is; the sound goes with it, and its own colliders do not muffle it */
    FSoundHandle PlayAt(const FSoundCue& Cue, FEntity Entity, float VolumeScale = 1.0f);

    /** Starts Cue as a loop in Handle while bOn, and stops it when not */
    void SetLooping(FSoundHandle& Handle, const FSoundCue& Cue, bool bOn);

    /** Stops the sound of Handle */
    void Stop(FSoundHandle Handle);

    /** Holds every sound of the world while the game holds, and lets them go on with it */
    void OnPaused(bool bInPaused) override;

    /** Silences the world: stops its sounds, and starts none until unmuted */
    void SetMuted(bool bInMuted);

    /** True while the sound of Handle plays */
    [[nodiscard]] bool IsPlaying(FSoundHandle Handle) const;

    /** How the place around the listener rings */
    [[nodiscard]] const FSoundRoom& GetRoom() const { return Room; }

    /** How the placed sound of Handle comes to the listener, or null */
    [[nodiscard]] const FSoundPath* FindPath(FSoundHandle Handle) const;

private: // Types
    /** A sound that the world started; its place and its way are in the space, for one that has a place */
    struct FPlayed;

    /** The sound of an entity with a Sound component */
    struct FEmitter final
    {
        FEntity Entity;
        CSoundComponent Last;
        FSoundHandle Handle;
        bool bStarted = false;
    };

private: // Functions
    /** Starts Cue's sound, held while the world is paused */
    FSoundHandle Start(const FSoundCue& Cue, float Volume, bool bLoop, TOptional<FVector> Place, FEntity Follows, bool bWallsCount);

    /** Starts, stops and changes the sounds of the entities */
    void UpdateEmitters(MWorld& World);

    /** Finds the ears of World, and gives the entity that has them */
    [[nodiscard]] FEntity FindListener(MWorld& World, FSoundListener& Out) const;

    /** Mixes the box that the listener is in, if any, into Room, and brings the effects of the buses up to date */
    void UpdateRoom(MWorld& World, const FSoundListener& Listener, const struct FSoundSettings& Settings);

    /** The sound of Handle, or null */
    [[nodiscard]] FPlayed* Find(FSoundHandle Handle) const;

    /** Stops every sound the world started */
    void StopAll();

    /** The sound of Reference, loaded on first use; null when it cannot load, which the log says once until its file changes */
    [[nodiscard]] TSharedPtr<ASoundAsset> FindSound(const TAssetRef<ASoundAsset>& Reference);

private: // Variables
    /** Plays the sounds; null when the session has no audio or assets */
    class SAudioSubsystem* Audio = nullptr;

    /** Finds the sounds' files; null when the session has none */
    const class MAssetRegistry* Assets = nullptr;

    /** The session's settings, which hold FAudioSettings; null without settings */
    const class MSettingRegistry* Values = nullptr;

    /** The sounds that this world played, so short ones are not read again; null for one that failed */
    TAssetStore<TSharedPtr<ASoundAsset>> Loaded;

    /** The sounds the world started that may still play */
    TArray<TUniquePtr<FPlayed>> Playing;

    /** The entities with a Sound component */
    TEntityFollower<FEmitter, CSoundComponent> Emitters;

    /** What the solid things of the world do to the sounds, and how the place around the listener rings with its box in it */
    TUniquePtr<class MSoundSpace> Space;
    FSoundRoom Room;

    /** The buses that this world gave effects */
    TArray<FString> ChangedBuses;

    /** Makes the same sound a little different each time */
    FRandomStream Random = FRandomStream(1);

    /** True while the world's sounds are held */
    bool bPaused = false;

    /** True while the world starts no sounds */
    bool bMuted = false;

    /** The debug category of sounds */
    static constexpr FStringView Category = "sounds";
};
