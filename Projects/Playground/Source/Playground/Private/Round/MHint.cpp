#include "Round/MHint.h"

#include "Characters/MPlayerControl.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Round/MRound.h"

void MHint::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &MHint::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &MHint::OnTouchEnd);
}

void MHint::OnTouchBegin(const FTouch3D& Touch)
{
    MRound* const Round = GetWorld().FindSubsystem<MRound>();
    if (Round != nullptr && Touch.Other.FindBehavior<MPlayerControl>() != nullptr)
    {
        Round->ShowHint(Text);
    }
}

void MHint::OnTouchEnd(MEntity Other)
{
    MRound* const Round = GetWorld().FindSubsystem<MRound>();
    if (Round != nullptr && Other.FindBehavior<MPlayerControl>() != nullptr)
    {
        Round->HideHint(Text);
    }
}
