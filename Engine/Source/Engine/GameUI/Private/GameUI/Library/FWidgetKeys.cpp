#include "GameUI/Library/FWidgetKeys.h"

#include "Input/MInput.h"

void FWidgetKeys::AddKeyBindings(FWidgetBindings& Bindings, const MInput& Input, bool bUpperCase)
{
    for (const FInputActionInfo& Action : Input.GetActions().GetActions())
    {
        const FString Keys = Input.GetActionKeys(Input.FindAction(Action.Name));
        Bindings.Texts.Add(FString::Format("Keys.{}", Action.Name), bUpperCase ? Keys.ToUpper() : Keys);
    }
}
