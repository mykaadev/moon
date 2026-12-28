#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"

// What a named value of a material graph is
enum class EMaterialValueKind : uint8
{
    Number,
    Color,
    Image,
};

// What a material puts in place of a named value of its graph
struct MSTRUCT(DisplayName("Material Value")) FMaterialValue final
{
    /** The name that the node of the graph has */
    MPROPERTY(EditAnywhere, Tooltip("The name that a Number, a Color or an image has in the graph"))
    FString Name;

    MPROPERTY(EditAnywhere)
    EMaterialValueKind Kind = EMaterialValueKind::Number;

    MPROPERTY(EditAnywhere, EditCondition("Kind == Number"))
    float Number = 0.0f;

    MPROPERTY(EditAnywhere, EditCondition("Kind == Color"))
    FColor Color = FColor::White();

    MPROPERTY(EditAnywhere, EditCondition("Kind == Image"), AssetType(FAssetsAssetTypes::Texture))
    FAssetId Image;

    /** True when both change the same value to the same */
    [[nodiscard]] bool operator==(const FMaterialValue& Other) const = default;
};
