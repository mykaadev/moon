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

// A type whose properties show only for some values of their siblings, and lists
struct FReflectedShaped final
{
    MPROPERTY(EditAnywhere)
    EReflectedShape Shape = EReflectedShape::Box;

    MPROPERTY(EditAnywhere)
    bool bHollow = false;

    MPROPERTY(EditAnywhere, EditCondition("Shape == Box"), Units("cm"))
    FVector Size = FVector(100.0f, 100.0f, 100.0f);

    MPROPERTY(EditAnywhere, EditCondition("Shape == Sphere | Capsule"), Units("cm"), ClampMin(0.0f))
    float Radius = 50.0f;

    MPROPERTY(EditAnywhere, EditCondition("bHollow"))
    float WallThickness = 5.0f;

    MPROPERTY(EditAnywhere, EditCondition("!bHollow"))
    float Density = 1.0f;

    MPROPERTY(EditAnywhere, Units("cm"), ClampMin(1.0f))
    TArray<float> Steps;

    MPROPERTY(EditAnywhere)
    TArray<FReflectedSpot> Spots;
};

// A type whose properties sit in #if branches, as the compiler sees them
struct FReflectedBranches final
{
#if 0
    MPROPERTY(EditAnywhere)
    int32 Gone = 0;
#elif 1
    MPROPERTY(EditAnywhere)
    int32 Kept = 0;
#else
    MPROPERTY(EditAnywhere)
    int32 Other = 0;
#endif
};

// A type with words for players
struct FReflectedWords final
{
    MPROPERTY(EditAnywhere, Localized("Items.Names"))
    FString Title;

    MPROPERTY(Localized("Items.Lines"))
    TArray<FString> Lines;

    MPROPERTY(EditAnywhere)
    FString Code;
};
