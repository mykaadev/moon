#include "Behaviors/MSlasher.h"

#include "Animators/Library/FAnimators.h"
#include "Input/MInput.h"
#include "World/MWorld.h"

void MSlasher::OnSetup()
{
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        SlashAction = Input->FindAction("Slash");
    }
}

void MSlasher::OnUpdate(float)
{
    if (SlashAction.IsValid() && Input->WasActionPressed(SlashAction))
    {
        FAnimators::Fire(GetEntity(), "Slash");
    }
}
