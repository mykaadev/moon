#include "Ship/MMiningLaser.h"

#include "Rocks/MRock.h"
#include "Run/MMiningRun.h"
#include "Ship/MShipController.h"

MMiningLaser::MMiningLaser()
{
    SetTickGroup(ETickGroup::PostPhysics);
}

void MMiningLaser::OnSetup()
{
    Run = GetWorld().GetSubsystem<MMiningRun>();
    Controller = FindBehavior<MShipController>();
}

void MMiningLaser::OnFixedUpdate(float FixedDeltaTime)
{
    if (Run == nullptr || !Run->IsActive())
    {
        return;
    }
    const MEntity InRange = Controller != nullptr && Controller->Controls.bMine ? Run->FindRockInRange() : MEntity();
    if (!InRange.IsValid())
    {
        Target = MEntity();
        Timer = 0.0f;
        return;
    }
    if (Target != InRange)
    {
        Timer = 0.0f;
    }
    Target = InRange;

    Timer += FixedDeltaTime;
    MRock& Rock = *InRange.FindBehavior<MRock>();
    while (Timer >= MMiningRun::MiningInterval && Rock.Ore > 0)
    {
        Timer -= MMiningRun::MiningInterval;
        --Rock.Ore;
        Run->AddCarriedOre(1);
    }
    if (Rock.Ore == 0)
    {
        Run->RemoveRock(InRange);
        Target = MEntity();
        Timer = 0.0f;
    }
}
