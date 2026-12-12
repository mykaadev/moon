#pragma once

#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"

// Gives widgets the inputs of each input action as texts named Keys.<Action>, so a widget's
// text can say "{Keys.Mine} to mine" and follow the bindings
class FWidgetKeys final
{
public: // Functions
    FWidgetKeys() = delete;

    /** Adds a Keys.<Action> text to Bindings for each action of Input, in upper case when bUpperCase */
    static void AddKeyBindings(FWidgetBindings& Bindings, const class MInput& Input, bool bUpperCase = false);
};
