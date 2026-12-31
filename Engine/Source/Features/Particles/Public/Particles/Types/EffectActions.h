#pragma once

#include "Assets/Types/FAssetId.h"
#include "World/Actions/Types/FAction.h"

// The actions of effects

// Plays an effect
struct MSTRUCT(DisplayName("Play Effect"), Category("Actions"), Tooltip("Plays an effect once, such as an explosion. It stays where it was made")) FPlayEffectAction final : public FAction
{
    MPROPERTY(EditAnywhere, AssetType("Effect"), Tooltip("One that ends by itself, such as Explosion. One that loops belongs on an entity"))
    FAssetId Effect;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("Where: the name of a role, a child or any entity. Empty for the one that it is about"))
    FString Who;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far from the entity, as it faces. In a 2D scene Y is right and Z is up"))
    FVector Offset;

    MPROPERTY(EditAnywhere, ClampMin(0.01f), Tooltip("How large it is: 1 is as it was made"))
    float Scale = 1.0f;

    TResult<void> Run(const FActionRun& Run) const override;
    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] FString FindProblem() const override;
};
