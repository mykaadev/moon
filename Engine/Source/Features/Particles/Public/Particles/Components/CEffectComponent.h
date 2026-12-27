#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Particles/Types/FEffectValue.h"

// Plays an effect where the entity is
struct MSTRUCT(DisplayName("Effect"), Tooltip("Plays an effect, such as a fire, where the entity is")) CEffectComponent final
{
    /** The effect */
    MPROPERTY(EditAnywhere, AssetType("Effect"))
    FAssetId Effect;

    /** True while it plays. From false to true it starts from the beginning; to false, no more particles appear */
    MPROPERTY(EditAnywhere, DisplayName("Plays"), Tooltip("Turn it on to start the effect. Turned off, no more particles appear and those there live on"))
    bool bPlays = true;

    /** Multiplies the color of every particle */
    MPROPERTY(EditAnywhere, Tooltip("Multiplies the color of its particles"))
    FColor Tint = FColor::White();

    /** In a 2D scene, its place among the sprites, from the back to the front */
    MPROPERTY(EditAnywhere, Tooltip("In a 2D scene, its place among the sprites: a higher one is in front"))
    int32 DrawOrder = 0;

    /** Its own numbers for values of the effect */
    MPROPERTY(EditAnywhere, Tooltip("Its own numbers for the values of the effect, by name"))
    TArray<FEffectValue> Values;
};
