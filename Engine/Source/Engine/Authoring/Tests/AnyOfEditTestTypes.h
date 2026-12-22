#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "Reflection/TAnyOf.h"
#include "World/FEntityRef.h"

// A kind of effects
struct MSTRUCT(DisplayName("Effect")) FEditTestEffect
{
};

struct MSTRUCT(DisplayName("Heal")) FEditTestHeal final : public FEditTestEffect
{
    MPROPERTY(EditAnywhere)
    int32 Amount = 10;
};

struct MSTRUCT(DisplayName("Show")) FEditTestShow final : public FEditTestEffect
{
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Picture;

    MPROPERTY(EditAnywhere)
    FEntityRef Where;
};

// A component with effects
struct FEditTestEffectsComponent final
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FEditTestEffect> OnUse;

    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FEditTestEffect>> OnEat;
};
