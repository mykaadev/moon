#include "Sandbox/Behaviors/BSlasherBehavior.h"

#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "World/Objects/MWorld.h"

void BSlasherBehavior::OnSetup()
{
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input != nullptr)
    {
        SlashAction = Input->FindAction("Slash");
    }
}

void BSlasherBehavior::OnUpdate(float)
{
    if (SlashAction.IsValid() && Input->WasActionPressed(SlashAction))
    {
        LAnimatorsLibrary::Fire(GetEntity(), "Slash");
    }
}
