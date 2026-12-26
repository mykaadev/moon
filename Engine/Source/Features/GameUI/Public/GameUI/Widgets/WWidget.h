#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

// A widget that a class of the game draws; register the class in MWidgetTypeRegistry
class WWidget
{
public: // Functions
    /** Virtual, so a screen can destroy the widget that a game made */
    virtual ~WWidget() = default;

    WWidget(const WWidget&) = delete;
    WWidget& operator=(const WWidget&) = delete;

    /** Draws the widget in the box Rect of Canvas, with Scale points per unit of the screen; Localization gives words in the language of the player */
    virtual void OnDraw(const class WUICanvasWidget& Canvas, const FWidgetRect& Rect, const FWidgetBindings& Bindings, const class SLocalizationSubsystem& Localization, float Scale) = 0;

    /** Adds the names that it reads from the bindings, so components and the editor can fill them */
    virtual void AddNames(TArray<FWidgetBindingName>& /*Names*/) const {}

protected:
    /** A widget with its default values */
    WWidget() = default;
};
