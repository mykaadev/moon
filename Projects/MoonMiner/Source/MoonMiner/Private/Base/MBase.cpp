#include "Base/MBase.h"

#include "Audio/MSoundPlayer.h"
#include "Components/Data/Components.h"
#include "Run/MMiningRun.h"
#include "World/FScenePlane.h"

MBase::MBase()
{
    SetTickGroup(ETickGroup::PostPhysics);
}

void MBase::OnSetup()
{
    Run = GetWorld().FindSubsystem<MMiningRun>();
    Sounds = GetWorld().FindSubsystem<MSoundPlayer>();
}

void MBase::OnFixedUpdate(float FixedDeltaTime)
{
    if (Run != nullptr && Run->IsActive() && Run->IsShipInBase())
    {
        if (Run->RefillAndBank(FixedDeltaTime) > 0 && Sounds != nullptr)
        {
            Sounds->Play(BankSound);
        }
    }
}

void MBase::OnUpdate(float DeltaTime)
{
    // It turns in frame time, so it is not blended between steps
    FTransformComponent& Transform = GetEntity().EditComponent<FTransformComponent>();
    const FScenePlane Plane = FScenePlane::Of(GetWorld());
    const float Angle = Plane.ToPlaneAngle(Transform.Local.Rotation) + FMath::DegreesToRadians(TurnRate) * DeltaTime;
    Transform.Local.Rotation = Plane.FromPlaneAngle(Angle);
    Transform.bTeleport = true;
}
