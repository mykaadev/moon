#pragma once

#include "CoreMinimal.h"
#include "Developer/InputMonitor/Data/FInputMonitorActions.h"
#include "Developer/InputMonitor/Data/FInputMonitorData.h"

// The Input Monitor's work: keeping the newest action events, switching contexts on and off to
// try them, sorting the actions into pads and lamps, and describing events for people
class FInputMonitor final
{
public: // Functions
    FInputMonitor() = delete;

    /** Keeps this frame's action events of Input. Called once per frame */
    static void Update(FInputMonitorData& Data, const class MInput& Input);

    /** Turns the input context Name of Input on or off */
    static void SetContextActive(class MInput& Input, FStringView Name, bool bActive);

    /** The actions of Input, sorted into pads and lamps */
    [[nodiscard]] static FInputMonitorActions GetActions(const class MInput& Input);

    /** What an action that fires gives, for people: its value, or "triggered" */
    [[nodiscard]] static FString FormatValue(const FInputActionInfo& Action);

    /** An event for people, such as "Keyboard.W → Move" */
    [[nodiscard]] static FString FormatEvent(const FInputActionEvent& Event);
};
