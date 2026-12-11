#include "DeveloperTools/Library/FDeveloperInput.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Input/MInput.h"
    #include "Input/MInputActions.h"

void FDeveloperInput::Update(FDeveloperInputData& Data, MApplication& Application)
{
    for (const FInputActionEvent& Event : Application.Get<MInput>().GetActions().GetEvents())
    {
        Data.Events.Add(Event);
    }
    while (Data.Events.Num() > FDeveloperInputData::MaxEvents)
    {
        Data.Events.RemoveAt(0);
    }
}

void FDeveloperInput::SetContextActive(MApplication& Application, FStringView Name, bool bActive)
{
    MInput& Input = Application.Get<MInput>();
    if (bActive)
    {
        Input.ActivateContext(Name);
    }
    else
    {
        Input.DeactivateContext(Name);
    }
}

FDeveloperInputActions FDeveloperInput::GetActions(MApplication& Application)
{
    FDeveloperInputActions Sorted;
    for (const FInputActionInfo& Action : Application.Get<MInput>().GetActions().GetActions())
    {
        (Action.Type == EInputValueType::Axis2D ? Sorted.Pads : Sorted.Lamps).Add(Action);
    }
    return Sorted;
}

FString FDeveloperInput::FormatEvent(const FInputActionEvent& Event)
{
    switch (Event.Change)
    {
    case EInputActionChange::Started: return FString::Format("{} \xE2\x86\x92 {}", Event.Input, Event.Action);
    case EInputActionChange::Ended:   return FString::Format("{} ended", Event.Action);
    case EInputActionChange::Blocked: return FString::Format("{} \xE2\x86\x92 {} (blocked: {} consumes it)", Event.Input, Event.Action, Event.BlockedBy);
    }
    return Event.Action;
}

#endif
