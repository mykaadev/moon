#pragma once

#include "Core/CoreMinimal.h"

// How big a thing is
enum class ESavedSize : uint8
{
    Small,
    Medium,
    VeryLarge = 7,
};

// Where a thing starts, held by FSavedThing
struct FSavedPlace final
{
    FSavedPlace() = default;
    explicit FSavedPlace(const FVector& InLocation)
        : Location(InLocation)
    {
    }

    MPROPERTY(EditAnywhere)
    FVector Location;

    MPROPERTY(EditAnywhere)
    FQuat Rotation;
};

// A type with each type of value that the text holds
struct FSavedThing final
{
    MPROPERTY(EditAnywhere)
    bool bVisible = true;

    MPROPERTY(EditAnywhere, Redirect("Count"))
    int32 Amount = 1;

    MPROPERTY(EditAnywhere)
    float Speed = 2.5f;

    MPROPERTY(EditAnywhere)
    FString Label = "Thing";

    MPROPERTY(EditAnywhere)
    FVector2 Size = FVector2(100.0f, 100.0f);

    MPROPERTY(EditAnywhere)
    FColor Tint = FColor(255, 255, 255, 255);

    MPROPERTY(EditAnywhere)
    FSavedPlace Place;

    MPROPERTY(VisibleAnywhere, Transient)
    float Age = 0.0f;

    MPROPERTY(SaveGame)
    int32 Score = 0;

    MPROPERTY(EditAnywhere)
    ESavedSize Type = ESavedSize::Small;
};

// A stop on a route, an element of FSavedRoute's list of structs
struct FSavedStop final
{
    MPROPERTY(EditAnywhere)
    FString Name = "Stop";

    MPROPERTY(EditAnywhere)
    float Wait = 1.0f;

    MPROPERTY(EditAnywhere)
    FSavedPlace Place;
};

// A stop that gives its place other values than the place's own defaults
struct FSavedHighStop final
{
    MPROPERTY(EditAnywhere)
    FSavedPlace Place = FSavedPlace(FVector(0.0f, 0.0f, 500.0f));
};

// A type with a list of structs whose own structs have other defaults
struct FSavedHighRoute final
{
    MPROPERTY(EditAnywhere)
    TArray<FSavedHighStop> Stops;
};

// A type with lists of values and of structs
struct FSavedRoute final
{
    MPROPERTY(EditAnywhere)
    float Speed = 1.0f;

    MPROPERTY(EditAnywhere)
    TArray<FVector> Points;

    MPROPERTY(EditAnywhere)
    TArray<FSavedStop> Stops;

    MPROPERTY(EditAnywhere)
    TArray<int32> Weights = {1, 2};
};
