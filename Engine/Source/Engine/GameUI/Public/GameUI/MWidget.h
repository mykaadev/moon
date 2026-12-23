#pragma once

#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"

// A widget that a class of the game draws; register the class in MWidgetTypes
class MWidget
{
public: // Functions
    /** Virtual, so a screen can destroy the widget that a game made */
    virtual ~MWidget() = default;

    MWidget(const MWidget&) = delete;
    MWidget& operator=(const MWidget&) = delete;

    /** Draws the widget in the box Rect of Canvas, with Scale points per unit of the screen; Localization gives words in the language of the player */
    virtual void OnDraw(const class SUICanvas& Canvas, const FWidgetRect& Rect, const FWidgetBindings& Bindings, const class MLocalization& Localization, float Scale) = 0;

    /** Adds the names that it reads from the bindings, so components and the editor can fill them */
    virtual void AddNames(TArray<FWidgetBindingName>& /*Names*/) const {}

protected:
    /** A widget with its default values */
    MWidget() = default;
};
