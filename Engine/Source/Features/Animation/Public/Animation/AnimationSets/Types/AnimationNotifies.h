#pragma once

#include "Animation/AnimationSets/Types/FAnimationNotify.h"
#include "Assets/Types/FAssetId.h"
#include "Audio/Types/FSoundCue.h"
#include "World/Types/FWorldAssetTypes.h"

// The notifies that come with the engine

// Tells gameplay a name
struct MSTRUCT(DisplayName("Name"), Tooltip("Tells the behaviors of the entity a name, such as Footstep")) FNameNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, Tooltip("What the behaviors hear, such as Footstep"))
    FString Name;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
    void OnEnd(const FAnimationNotifyRun& Run) const override;
    [[nodiscard]] FString GetText() const override { return Name; }
    [[nodiscard]] FString FindProblem() const override;
};

// Plays a sound where the entity is
struct MSTRUCT(DisplayName("Sound"), Tooltip("Plays a sound where the entity is")) FSoundNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere)
    FSoundCue Sound;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
};

// Plays an effect where the entity is
struct MSTRUCT(DisplayName("Effect"), Tooltip("Plays an effect once, such as dust below a foot. It stays where it was made")) FEffectNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, AssetType("Effect"), Tooltip("One that ends by itself, such as Explosion"))
    FAssetId Effect;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far from the entity, as it faces. In a 2D scene Y is right and Z is up, and a mirrored sequence mirrors it"))
    FVector Offset;

    MPROPERTY(EditAnywhere, ClampMin(0.01f), Tooltip("How large it is: 1 is as it was made"))
    float Scale = 1.0f;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
};

// Makes an instance of a prefab
struct MSTRUCT(DisplayName("Spawn Prefab"), Tooltip("Makes an instance of a prefab, such as dust below a foot")) FSpawnNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Prefab;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far from the entity: X to the right and Y up. A mirrored sequence mirrors it"))
    FVector2 Offset;

    MPROPERTY(EditAnywhere, Tooltip("On to move with the entity, off to stay where it was made"))
    bool bAttached = false;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
};

// A named rectangle that is there while its range lasts, such as the reach of a sword
struct MSTRUCT(DisplayName("Box"), Tooltip("A named rectangle that is there while its range lasts, such as the reach of a sword")) FBoxNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, Tooltip("What gameplay asks for, such as Hit"))
    FString Name = "Hit";

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("The middle, from the entity: X to the right and Y up. A mirrored sequence mirrors it"))
    FVector2 Middle;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"))
    FVector2 Size = FVector2(50.0f, 50.0f);

    [[nodiscard]] FString GetText() const override { return Name; }
    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Pictures; }
    [[nodiscard]] FString FindProblem() const override;
};
