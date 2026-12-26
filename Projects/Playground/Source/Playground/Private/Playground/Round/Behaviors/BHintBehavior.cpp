#include "Playground/Round/Behaviors/BHintBehavior.h"

#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"

void BHintBehavior::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &BHintBehavior::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &BHintBehavior::OnTouchEnd);
}

void BHintBehavior::OnTouchBegin(const FTouch3D& Touch)
{
    SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>();
    if (Round != nullptr && Touch.Other.FindBehavior<BPlayerControlBehavior>() != nullptr)
    {
        Round->ShowHint(Text);
    }
}

void BHintBehavior::OnTouchEnd(FEntity Other)
{
    SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>();
    if (Round != nullptr && Other.FindBehavior<BPlayerControlBehavior>() != nullptr)
    {
        Round->HideHint(Text);
    }
}
