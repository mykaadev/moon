#pragma once

#include "CoreMinimal.h"
#include "GameUI/MWidget.h"

// A widget that a game draws, with one value to set
class MTestDial final : public MWidget
{
public:
    void OnDraw(const SUICanvas&, const FWidgetRect&, const FWidgetBindings&, const MLocalization&, float) override {}

    /** How far it turns */
    MPROPERTY(EditAnywhere)
    float Range = 90.0f;

    /** What stands below it */
    MPROPERTY(EditAnywhere, Localized("Dials"))
    FString Label = "Speed";
};

// A component that a HUD shows
struct FTestHealthComponent final
{
    MPROPERTY(EditAnywhere)
    float Current = 30.0f;

    MPROPERTY(EditAnywhere)
    float Max = 120.0f;

    MPROPERTY(EditAnywhere)
    bool bHurt = true;
};

// A component whose name players read
struct FTestShopComponent final
{
    MPROPERTY(EditAnywhere, Localized("Shops"))
    FString Title = "Bakery";

    MPROPERTY(EditAnywhere)
    FString Code = "B1";
};
