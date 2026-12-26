#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Widgets/WWidget.h"

// A widget that a game draws, with one value to set
class WTestDialWidget final : public WWidget
{
public:
    void OnDraw(const WUICanvasWidget&, const FWidgetRect&, const FWidgetBindings&, const SLocalizationSubsystem&, float) override {}

    /** How far it turns */
    MPROPERTY(EditAnywhere)
    float Range = 90.0f;

    /** What stands below it */
    MPROPERTY(EditAnywhere, Localized("Dials"))
    FString Label = "Speed";
};

// A component that a HUD shows
struct CTestHealthComponent final
{
    MPROPERTY(EditAnywhere)
    float Current = 30.0f;

    MPROPERTY(EditAnywhere)
    float Max = 120.0f;

    MPROPERTY(EditAnywhere)
    bool bHurt = true;
};

// A component whose name players read
struct CTestShopComponent final
{
    MPROPERTY(EditAnywhere, Localized("Shops"))
    FString Title = "Bakery";

    MPROPERTY(EditAnywhere)
    FString Code = "B1";
};
