#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

// Gives widgets each input action's inputs as texts named Keys.<Action>
class LWidgetKeysLibrary final
{
public: // Functions
    LWidgetKeysLibrary() = delete;

    /** Adds a Keys.<Action> text to Bindings for each action of Input, in upper case when bUpperCase */
    static void AddKeyBindings(FWidgetBindings& Bindings, const class SInputSubsystem& Input, bool bUpperCase = false);
};
