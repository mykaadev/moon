#pragma once

#include "Core/CoreMinimal.h"

// A position with properties of its own, held by FReflectedHealth
struct FReflectedSpot final
{
    MPROPERTY(EditAnywhere)
    FVector2 Position = FVector2(1.0f, 2.0f);

    MPROPERTY(EditAnywhere)
    int32 Floor = 3;
};

// A type with each type of marker
struct MSTRUCT(DisplayName("Health")) FReflectedHealth final
{
    MPROPERTY(EditAnywhere, Category("Health"), ClampMin(0.0f), ClampMax(500.0f), Tooltip("Hit points"))
    float MaxHealth = 100.0f;

    MPROPERTY(VisibleAnywhere, Transient)
    bool bIsDead = false;

    MPROPERTY(SaveGame, Redirect("Deaths"))
    int32 TimesDied = 0;

    MPROPERTY()
    FString Title = "Miner";

    MPROPERTY(EditAnywhere)
    FReflectedSpot Spawn;

    float NotAProperty = 7.0f;
};

// The shape of a test collider, read by the edit conditions of FReflectedShaped
enum class EReflectedShape : uint8
{
    Box,
    Sphere,
    Capsule,
    Mesh,
};

