#pragma once

#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"

// Gives widgets each input action's inputs as texts named Keys.<Action>
class FWidgetKeys final
{
public: // Functions
    FWidgetKeys() = delete;

    /** Adds a Keys.<Action> text to Bindings for each action of Input, in upper case when bUpperCase */
    static void AddKeyBindings(FWidgetBindings& Bindings, const class MInput& Input, bool bUpperCase = false);
};
