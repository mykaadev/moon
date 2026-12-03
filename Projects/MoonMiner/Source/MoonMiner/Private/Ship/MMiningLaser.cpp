#include "Ship/MMiningLaser.h"

#include "Audio/MSoundPlayer.h"
#include "Components/Data/Components.h"
#include "Rocks/MRock.h"
#include "World/Library/FTopDownPlane.h"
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
    Sounds = GetWorld().GetSubsystem<MSoundPlayer>();
}

void MMiningLaser::OnDisable()
{
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(HumLoop, HumSound, false);
    }
}

void MMiningLaser::OnFixedUpdate(float FixedDeltaTime)
{
    if (Run == nullptr || !Run->IsActive())
    {
        Target = MEntity();
        OnDisable();
        return;
    }
    const MEntity InRange = Controller != nullptr && Controller->Controls.bMine ? Run->FindRockInRange() : MEntity();
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(HumLoop, HumSound, InRange.IsValid(), {.Volume = 0.35f});
    }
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
    while (Timer >= Interval && Rock.Ore > 0)
    {
        Timer -= Interval;
        --Rock.Ore;
        Run->AddCarriedOre(1);
        if (Sounds != nullptr)
        {
            Sounds->Play(OreSound, {.Volume = 0.6f, .Position = FTopDownPlane::ToPlane(InRange.Get<FTransformComponent>().World.Location)});
        }
    }
    if (Rock.Ore == 0)
    {
        Run->RemoveRock(InRange);
        Target = MEntity();
        Timer = 0.0f;
    }
}
