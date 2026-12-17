#include "Developer/InputMonitor/Library/FInputMonitor.h"

#include "Input/MInput.h"
#include "Input/MInputActions.h"

void FInputMonitor::Update(FInputMonitorData& Data, const MInput& Input)
{
    for (const FInputActionEvent& Event : Input.GetActions().GetEvents())
    {
        Data.Events.Add(Event);
    }
    while (Data.Events.Num() > FInputMonitorData::MaxEvents)
    {
        Data.Events.RemoveAt(0);
    }
}

void FInputMonitor::SetContextActive(MInput& Input, FStringView Name, bool bActive)
{
    if (bActive)
    {
        Input.ActivateContext(Name);
    }
    else
    {
        Input.DeactivateContext(Name);
    }
}

FInputMonitorActions FInputMonitor::GetActions(const MInput& Input)
{
    FInputMonitorActions Sorted;
    for (const FInputActionInfo& Action : Input.GetActions().GetActions())
    {
        (Action.Type == EInputValueType::Axis2D ? Sorted.Pads : Sorted.Lamps).Add(Action);
    }
    return Sorted;
}

FString FInputMonitor::FormatValue(const FInputActionInfo& Action)
{
    switch (Action.Type)
    {
    case EInputValueType::Axis1D:
    case EInputValueType::Delta1D:
        return FString::Format("{:+.2f}", Action.Value.X);
    case EInputValueType::Axis2D:
    case EInputValueType::Delta2D:
        return FString::Format("{:+.2f}, {:+.2f}", Action.Value.X, Action.Value.Y);
    case EInputValueType::Bool:
    case EInputValueType::Count:
        break;
    }
    return "triggered";
}

FString FInputMonitor::FormatEvent(const FInputActionEvent& Event)
{
    switch (Event.Change)
    {
    case EInputActionChange::Started: return FString::Format("{} \xE2\x86\x92 {}", Event.Input, Event.Action);
    case EInputActionChange::Ended:   return FString::Format("{} ended", Event.Action);
    case EInputActionChange::Blocked: return FString::Format("{} \xE2\x86\x92 {} (blocked: {} consumes it)", Event.Input, Event.Action, Event.BlockedBy);
    }
    return Event.Action;
}
