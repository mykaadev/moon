#include "GameUI/Libraries/LWidgetKeysLibrary.h"

#include "Input/Subsystems/SInputSubsystem.h"

void LWidgetKeysLibrary::AddKeyBindings(FWidgetBindings& Bindings, const SInputSubsystem& Input, bool bUpperCase)
{
    for (const FInputActionInfo& Action : Input.GetActions().GetActions())
    {
        const FString Keys = Input.GetActionKeys(Input.FindAction(Action.Name));
        Bindings.Texts.Add(FString::Format("Keys.{}", Action.Name), bUpperCase ? Keys.ToUpper() : Keys);
    }
}
