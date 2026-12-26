#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Reflection/Types/TAnyOf.h"

// A struct inside FChangesTestValues
struct FChangesTestPlace final
{
    /** A value of three numbers */
    MPROPERTY(EditAnywhere)
    FVector Location;

    /** A value of one number */
    MPROPERTY(EditAnywhere)
    float Size = 1.0f;
};

// How a thing feels
enum class EChangesTestFeel : uint8
{
    Soft,
    Hard,
};

// A kind with types to pick from
struct MSTRUCT(DisplayName("Test Shape")) FChangesTestShape
{
};

struct MSTRUCT(DisplayName("Ball"), Category("Round"), Tooltip("It rolls")) FChangesTestBall final : public FChangesTestShape
{
    /** Its size */
    MPROPERTY(EditAnywhere)
    float Size = 1.0f;

    /** Its weight */
    MPROPERTY(EditAnywhere)
    int32 Weight = 1;
};

struct MSTRUCT(DisplayName("Wall")) FChangesTestWall final : public FChangesTestShape
{
    /** Its size */
    MPROPERTY(EditAnywhere)
    float Size = 5.0f;
};

// Values that several objects hold
struct FChangesTestValues final
{
    /** A text */
    MPROPERTY(EditAnywhere)
    FString Title;

    /** A struct in the struct */
    MPROPERTY(EditAnywhere)
    FChangesTestPlace Place;

    /** A list */
    MPROPERTY(EditAnywhere)
    TArray<int32> Numbers;

    /** A value of any type */
    MPROPERTY(EditAnywhere)
    TAnyOf<FChangesTestShape> Shape;

    /** A list of values of any type */
    MPROPERTY(EditAnywhere)
    TArray<TAnyOf<FChangesTestShape>> Shapes;

    /** One of a few values */
    MPROPERTY(EditAnywhere)
    EChangesTestFeel Feel = EChangesTestFeel::Hard;
};
