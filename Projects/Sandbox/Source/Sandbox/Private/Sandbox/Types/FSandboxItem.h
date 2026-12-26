#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Sandbox/Types/SandboxItemEffects.h"

// How often an item is found
enum class ESandboxRarity : uint8
{
    Common,
    Rare,
    Legendary,
};

// Where an item is found
struct FSandboxItemPlace final
{
    /** The least depth, in meters */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("m"))
    float MinDepth = 0.0f;

    /** The most depth, in meters */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("m"))
    float MaxDepth = 100.0f;
};

// An item, as a data file holds it: one of each kind of field
struct FSandboxItem final
{
    /** The name that the player sees */
    MPROPERTY(EditAnywhere, Localized("Items.Names"))
    FString Title;

    /** What it costs */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Price = 10;

    /** How often it is found */
    MPROPERTY(EditAnywhere)
    ESandboxRarity Rarity = ESandboxRarity::Common;

    /** Its color */
    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();

    /** Its picture */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Icon;

    /** True when many fit in one slot */
    MPROPERTY(EditAnywhere)
    bool bStacks = true;

    /** Where it is found */
    MPROPERTY(EditAnywhere)
    FSandboxItemPlace Place;

    /** Other names of it */
    MPROPERTY(EditAnywhere, Localized("Items.Names"))
    TArray<FString> OtherNames;

    /** What it does when it is used, each an effect of any type */
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FSandboxItemEffect>> OnUse;
};
