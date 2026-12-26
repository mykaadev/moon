#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"

// The kind of the tests: what an item does when it is used
struct MSTRUCT(DisplayName("Item Effect")) FTestEffect
{
    virtual ~FTestEffect() = default;

    /** What the effect adds to a score */
    [[nodiscard]] virtual int32 GetScore() const { return 0; }
};

// The part of a floor where an effect works, a struct inside a struct
struct FTestEffectCorner final
{
    MPROPERTY(EditAnywhere)
    int32 Number = 1;
};

// Where an effect works, a struct inside a type of the kind
struct FTestEffectPlace final
{
    FTestEffectPlace() = default;
    FTestEffectPlace(const FVector& InLocation, int32 InFloor)
        : Location(InLocation)
        , Floor(InFloor)
    {
    }

    MPROPERTY(EditAnywhere)
    FVector Location;

    MPROPERTY(EditAnywhere)
    int32 Floor = 3;

    MPROPERTY(EditAnywhere)
    FTestEffectCorner Corner;
};

// Gives health back
struct MSTRUCT(DisplayName("Heal"), Category("Body"), Tooltip("Gives health back")) FTestHeal final : public FTestEffect
{
    MPROPERTY(EditAnywhere)
    int32 Amount = 10;

    MPROPERTY(EditAnywhere)
    float Range = 1.0f;

    MPROPERTY(EditAnywhere)
    FTestEffectPlace Place = FTestEffectPlace(FVector(0.0f, 0.0f, 50.0f), 1);

    MPROPERTY(SaveGame)
    int32 TimesUsed = 0;

    /** Not a property, but a copy has it too */
    int32 Secret = 0;

    [[nodiscard]] int32 GetScore() const override { return Amount; }
};

// Keeps a body warm
struct FTestWarm final : public FTestEffect
{
    MPROPERTY(EditAnywhere)
    float Seconds = 60.0f;

    MPROPERTY(EditAnywhere)
    float Range = 5.0f;

    MPROPERTY(EditAnywhere)
    FString Amount = "a lot";
};

// Counts how many of it live
struct FTestAlive final
{
    FTestAlive() { ++Count; }
    FTestAlive(const FTestAlive&) { ++Count; }
    ~FTestAlive() { --Count; }
    FTestAlive& operator=(const FTestAlive&) = default;

    static inline int32 Count = 0;
};

// Runs effects of its own kind, one after the other
struct FTestAll final : public FTestEffect
{
    FTestAlive Alive;

    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FTestEffect>> Each;
};

// An item with effects
struct FTestEffectItem final
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FTestEffect> OnUse;

    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FTestEffect>> OnEat;

    MPROPERTY(EditAnywhere)
    int32 Price = 5;
};
