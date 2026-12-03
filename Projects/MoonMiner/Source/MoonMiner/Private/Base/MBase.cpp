#include "Base/MBase.h"

#include "Run/MMiningRun.h"

MBase::MBase()
{
    SetTickGroup(ETickGroup::PostPhysics);
}

void MBase::OnSetup()
{
    Run = GetWorld().GetSubsystem<MMiningRun>();
}

void MBase::OnFixedUpdate(float FixedDeltaTime)
{
    if (Run != nullptr && Run->IsActive() && Run->IsShipInBase())
    {
        Run->RefillAndBank(FixedDeltaTime);
    }
}
