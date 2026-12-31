#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetContent.h"

// A widget that a game draws, with one value to set
struct FTestDialContent final : public FWidgetContent
{
    /** How far it turns */
    MPROPERTY(EditAnywhere)
    float Range = 90.0f;

    /** What stands below it */
    MPROPERTY(EditAnywhere, Localized("Dials"))
    FString Label = "Speed";
};

// Something that a player carries
struct FTestItem final
{
    MPROPERTY(EditAnywhere)
    FString Name = "Rope";

    MPROPERTY(EditAnywhere)
    int32 Count = 2;
};

// A component that a HUD shows
struct CTestHealthComponent final
{
    MPROPERTY(EditAnywhere)
    TArray<FTestItem> Items = {FTestItem()};

    MPROPERTY(EditAnywhere)
    float Current = 30.0f;

    MPROPERTY(EditAnywhere)
    float Max = 120.0f;

    MPROPERTY(EditAnywhere)
    bool bHurt = true;
};

