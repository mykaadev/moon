#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperInputData.h"

#if !ENGINE_BUILD_SHIPPING

// The Input panel's work: keeping the newest action events, switching contexts on and off to
// try them, sorting the actions into pads and lamps, and describing events for people
class FDeveloperInput final
{
public: // Functions
    FDeveloperInput() = delete;

    /** Keeps this frame's action events. Called once per frame */
    static void Update(FDeveloperInputData& Data, class MApplication& Application);

    /** Turns the input context Name on or off */
    static void SetContextActive(class MApplication& Application, FStringView Name, bool bActive);

    /** The actions, sorted into pads and lamps */
    [[nodiscard]] static FDeveloperInputActions GetActions(class MApplication& Application);

    /** An event for people, such as "Keyboard.W → Move" */
    [[nodiscard]] static FString FormatEvent(const FInputActionEvent& Event);
};

#endif
