#pragma once

#include "Assets/Types/FAssetId.h"
#include "World/Actions/Types/FAction.h"
#include "World/Types/FWorldAssetTypes.h"

// The actions of scenes

// Makes an instance of a prefab
struct MSTRUCT(DisplayName("Spawn Prefab"), Category("Actions"), Tooltip("Makes an instance of a prefab, such as dust below a foot")) FSpawnPrefabAction final : public FAction
{
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Prefab;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("Where: the name of a role, a child or any entity. Empty for the one that it is about"))
    FString Who;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far from the entity, as it faces. In a 2D scene Y is right and Z is up"))
    FVector Offset;

    MPROPERTY(EditAnywhere, DisplayName("Attached"), Tooltip("On to move with the entity, off to stay where it was made"))
    bool bAttached = false;

    TResult<void> Run(const FActionRun& Run) const override;
    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] FString FindProblem() const override;
};

// Switches an entity on or off
struct MSTRUCT(DisplayName("Turn On or Off"), Category("Actions"), Tooltip("Shows an entity and lets it run, or hides and stops it")) FSwitchAction final : public FAction
{
    MPROPERTY(EditAnywhere, DisplayName("On"))
    bool bOn = true;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a role, a child or any entity. Empty for the one that it is about"))
    FString Who;

    TResult<void> Run(const FActionRun& Run) const override;
    TResult<void> Settle(const FActionRun& Each) const override { return Run(Each); }
    void Describe(FGraphNodeDesc& Out) const override;
};
