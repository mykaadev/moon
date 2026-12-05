#include "Ship/MThrusterFlame.h"

#include "Components/Data/Components.h"

MThrusterFlame::MThrusterFlame()
{
    SetTickGroup(ETickGroup::PostPhysics);
}

void MThrusterFlame::OnSetup()
{
    OnValidate();
    SetShown(false);
}

void MThrusterFlame::OnValidate()
{
    Linger = FMath::Clamp(Linger, 0.0f, 2.0f);
    FlameEntity = GetEntity();
    for (const FString& Name : Flame.Split("/", true))
    {
        FlameEntity = FlameEntity.IsValid() ? FlameEntity.FindChild(Name) : MEntity{};
    }
    if (Flame.IsEmpty() || (FlameEntity.IsValid() && !FlameEntity.Has<FSpriteComponent>()))
    {
        FlameEntity = MEntity{};
    }
}

void MThrusterFlame::OnUpdate(float DeltaTime)
{
    const MShipController* const Ship = Controller.Resolve(GetWorld());
    bool bFiring = false;
    if (Ship != nullptr)
    {
        switch (FiresWhen)
        {
            case EThrusterFiring::Thrust:
                bFiring = Ship->IsThrusting();
                break;
            case EThrusterFiring::TurnLeft:
                bFiring = Ship->GetTurning() > 0.1f;
                break;
            case EThrusterFiring::TurnRight:
                bFiring = Ship->GetTurning() < -0.1f;
                break;
        }
    }
    ShownFor = bFiring ? Linger + DeltaTime : FMath::Max(0.0f, ShownFor - DeltaTime);
    SetShown(ShownFor > 0.0f);
}

void MThrusterFlame::OnDisable()
{
    ShownFor = 0.0f;
    SetShown(false);
}

void MThrusterFlame::SetShown(bool bShown)
{
    if (FlameEntity.IsValid())
    {
        FlameEntity.Edit<FSpriteComponent>().bVisible = bShown;
    }
}
