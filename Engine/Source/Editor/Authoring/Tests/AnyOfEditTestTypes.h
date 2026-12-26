#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Types/FEntityRef.h"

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
struct CEditTestEffectsComponent final
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FEditTestEffect> OnUse;

    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FEditTestEffect>> OnEat;
};
