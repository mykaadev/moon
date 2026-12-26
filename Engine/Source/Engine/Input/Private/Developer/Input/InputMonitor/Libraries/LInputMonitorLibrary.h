#pragma once

#include "Core/CoreMinimal.h"
#include "Input/InputMonitor/Types/FInputMonitorActions.h"
#include "Input/InputMonitor/Types/FInputMonitorData.h"

// The Input Monitor's work with events, contexts and actions
class LInputMonitorLibrary final
{
public: // Functions
    LInputMonitorLibrary() = delete;

    /** Keeps this frame's action events of Input. Called once per frame */
    static void Update(FInputMonitorData& Data, const class SInputSubsystem& Input);

    /** Turns the input context Name of Input on or off */
    static void SetContextActive(class SInputSubsystem& Input, FStringView Name, bool bActive);

    /** The actions of Input, sorted into pads and lamps */
    [[nodiscard]] static FInputMonitorActions GetActions(const class SInputSubsystem& Input);

    /** What an action that fires gives, for people: its value, or "triggered" */
    [[nodiscard]] static FString FormatValue(const FInputActionInfo& Action);

    /** An event for people, such as "Keyboard.W → Move" */
    [[nodiscard]] static FString FormatEvent(const FInputActionEvent& Event);
};
