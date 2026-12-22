#pragma once

#include "CoreMinimal.h"
#include "Math/FVector.h"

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
};
