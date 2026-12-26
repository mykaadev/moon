#pragma once

#include "Core/CoreMinimal.h"

// An item of a game, as a data file holds it
struct FDataTestItem final
{
    /** What it costs */
    MPROPERTY(EditAnywhere)
    int32 Price = 10;

    /** Its names */
    MPROPERTY(EditAnywhere)
    TArray<FString> Names;
};
