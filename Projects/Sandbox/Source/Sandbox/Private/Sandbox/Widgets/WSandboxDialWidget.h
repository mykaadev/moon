#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "GameUI/Widgets/WWidget.h"

// A round gauge, as a game draws a widget of its own
class WSandboxDialWidget final : public WWidget
{
public: // Functions
    void OnDraw(const WUICanvasWidget& Canvas, const FWidgetRect& Rect, const FWidgetBindings& Bindings, const SLocalizationSubsystem& Localization, float Scale) override;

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
