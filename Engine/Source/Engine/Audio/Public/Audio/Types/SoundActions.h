#pragma once

#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Types/AudioTypes.h"
#include "World/Actions/Types/FAction.h"

// The actions of sounds

// Plays a sound
struct MSTRUCT(DisplayName("Play Sound"), Category("Actions"), Tooltip("Plays a sound once, where the entity is")) FPlaySoundAction final : public FAction
{
    MPROPERTY(EditAnywhere)
    TAssetRef<ASoundAsset> Sound;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1))
    float Volume = 1.0f;

    MPROPERTY(EditAnywhere, Advanced, Tooltip("How far it carries"))
    FSoundReach Reach;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("Where: the name of a role, a child or any entity. Empty for the one that it is about"))
    FString Who;

    MPROPERTY(EditAnywhere, DisplayName("Everywhere"), Tooltip("As loud wherever the listener is, such as music or a voice that tells the story"))
    bool bEverywhere = false;

    TResult<void> Run(const FActionRun& Run) const override;
    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] FString FindProblem() const override;
};
