#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector.h"

// What a scene value is
enum class ESceneValueKind : uint8
{
    Number,
    Color,
    Vector,
};

// A value that a scene has once, and that all its materials can read by its name
struct MSTRUCT(DisplayName("Scene Value")) FSceneValue final
{
    /** The name that the Scene Value nodes of materials have */
    MPROPERTY(EditAnywhere, Tooltip("The name that Scene Value nodes in material graphs have"))
    FString Name;

    MPROPERTY(EditAnywhere)
    ESceneValueKind Kind = ESceneValueKind::Number;

    MPROPERTY(EditAnywhere, EditCondition("Kind == Number"))
    float Number = 0.0f;

    MPROPERTY(EditAnywhere, EditCondition("Kind == Color"))
    FColor Color = FColor::White();

    MPROPERTY(EditAnywhere, EditCondition("Kind == Vector"))
    FVector Vector;
};
