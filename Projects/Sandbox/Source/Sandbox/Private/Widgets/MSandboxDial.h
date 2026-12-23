#pragma once

#include "CoreMinimal.h"
#include "GameUI/MWidget.h"
#include "Reflection/Library/FReflection.h"

// A round gauge, as a game draws a widget of its own
class MSandboxDial final : public MWidget
{
public: // Functions
    void OnDraw(const SUICanvas& Canvas, const FWidgetRect& Rect, const FWidgetBindings& Bindings, const MLocalization& Localization, float Scale) override;

    void AddNames(TArray<FWidgetBindingName>& Names) const override { Names.Emplace(Value, EWidgetBinding::Number); }

private: // Variables
    /** The number from 0 to 1 that the needle shows, by name */
    MPROPERTY(EditAnywhere, Tooltip("The number from 0 to 1 that the needle shows"))
    FString Value;

    /** How many marks go around it */
    MPROPERTY(EditAnywhere, ClampMin(2.0f), ClampMax(40.0f))
    int32 Marks = 10;

    /** The needle's color */
    MPROPERTY(EditAnywhere)
    FColor Needle = FColor::FromHex(0xE6B061);
};
