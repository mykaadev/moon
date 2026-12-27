#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "Particles/Types/FParticleScene.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"

// An effect that a game plays, to find it by
struct FEffectPlay final
{
    /** Its number; 0 for none */
    uint32 Number = 0;

    [[nodiscard]] bool operator==(const FEffectPlay& Other) const = default;
};

// Plays the effects of a world: those of its Effect components, and those that a game plays anywhere
class SEffectsSubsystem final : public SSubsystem
{
public: // Functions
    /** Constructor */
    SEffectsSubsystem();

    /** Lets go of every effect */
    ~SEffectsSubsystem() override;

    /** Registers the subsystem with Types */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Plays the effect asset Effect at Place until it is over, without an entity; one that loops plays until Stop */
    FEffectPlay Play(FAssetId Effect, const FTransform& Place);

    /** Plays Effect, which is no asset or not saved yet */
    FEffectPlay Play(const TSharedPtr<const struct FEffect>& Effect, const FTransform& Place);

    /** Moves the effect that Play started to Place */
    void Move(FEffectPlay Effect, const FTransform& Place);

    /** Sets the value Name of the effect that Play started */
    void SetValue(FEffectPlay Effect, FStringView Name, float Number);

    /** Lets no more particles appear in the effect that Play started; those there live on */
    void Stop(FEffectPlay Effect);

    /** Takes the effect that Play started away at once, with its particles */
    void Remove(FEffectPlay Effect);

    /** Plays Changed from now on in place of what Play started; the particles there stay */
    void Change(FEffectPlay Effect, const TSharedPtr<const FEffect>& Changed);

    /** Starts the effect of Entity from its beginning */
    void Restart(FEntity Entity);

    /** True while the effect that Play started still has or gets particles */
    [[nodiscard]] bool IsPlaying(FEffectPlay Effect) const;

    /** True to move effects that nobody sees too, such as while a tool looks ahead */
    void KeepMoving(bool bKeep) { bKeepsMoving = bKeep; }

    /** Gives particles a floor to hit at Height, for a window that shows an effect without a scene; none takes it away */
    void SetFloor(TOptional<float> Height) { Scene.Floor = Height; }

    /** How many particles there are */
    [[nodiscard]] int32 GetParticleCount() const;

    /** How many particles each emitter of the effect that Play started has */
    [[nodiscard]] TArray<int32> GetEmitterCounts(FEffectPlay Effect) const;

    /** Adds the box around most of what one sees of the effect that Play started to OutMin and OutMax: large and clear particles
     * count more than small and faint ones. False when it shows nothing */
    bool AddBounds(FEffectPlay Effect, FVector& OutMin, FVector& OutMax) const;

    //~ Begin SSubsystem
    void Initialize(class MSession& Session) override;
    void OnUpdate(class MWorld& World, float DeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;
    void AddToView(MWorld& World, struct FSceneView& View) override;
    //~ End SSubsystem

private: // Functions
    /** Makes what new components need, takes over what changed in the others, and lets go of effects that are over */
    void FindEffects(MWorld& World);

    /** The effect that Run plays, or null while it cannot be read */
    [[nodiscard]] const FEffect* FindEffect(const struct FEffectRun& Run) const;

    /** The effect that Play started, or null */
    [[nodiscard]] FEffectRun* FindRun(FEffectPlay Effect) const;

    /** Runs Work for each of Count things, on several threads when there are */
    void RunEach(int32 Count, const TFunction<void(int32)>& Work) const;

private: // Variables
    /** Reads effects; null when the session has none */
    class SDataLibrarySubsystem* Files = nullptr;

    /** Shares the work; null when the session has none */
    class MJobSystem* Jobs = nullptr;

    /** The effects that play, each at a place that stays */
    TArray<TUniquePtr<FEffectRun>> Runs;

    /** What particles can hit */
    FParticleScene Scene;

    /** True while effects that nobody sees move too */
    bool bKeepsMoving = false;

    /** The number of the last effect that Play started */
    uint32 LastNumber = 0;

    /** The number of the newest emitter */
    uint32 LastEmitter = 0;
};
