#include "Comms/MDishSweep.h"

#include "Components/Data/Components.h"
#include "Math/Library/FMath.h"
#include "World/MWorld.h"

void MDishSweep::OnStart()
{
    Mount = GetEntity().FindPartChild("PART_Mount");
    Dish = Mount.IsValid() ? Mount.FindPartChild("PART_Dish") : MEntity();
    MountRest = Mount.IsValid() ? Mount.Get<FTransformComponent>().Local.Rotation : FQuat::Identity();
    DishRest = Dish.IsValid() ? Dish.Get<FTransformComponent>().Local.Rotation : FQuat::Identity();
    PanPhase = 0.0f;
    TiltPhase = 0.0f;
}

void MDishSweep::OnUpdate(float DeltaTime)
{
    // Sines of each phase, which wraps so it keeps its precision: the mount about up, the dish about the axle, which runs along right
    PanPhase += DeltaTime / PanPeriod;
    PanPhase -= static_cast<float>(static_cast<int32>(PanPhase));
    TiltPhase += DeltaTime / TiltPeriod;
    TiltPhase -= static_cast<float>(static_cast<int32>(TiltPhase));
    if (Mount.IsValid())
    {
        const float Pan = FMath::DegreesToRadians(PanRange) * FMath::Sin(2.0f * FMath::Pi * PanPhase);
        Mount.Edit<FTransformComponent>().Local.Rotation = MountRest * FQuat::FromAxisAngle(FVector::Up(), Pan);
    }
    if (Dish.IsValid())
    {
        const float Tilt = FMath::DegreesToRadians(TiltRange) * FMath::Sin(2.0f * FMath::Pi * TiltPhase);
        Dish.Edit<FTransformComponent>().Local.Rotation = DishRest * FQuat::FromAxisAngle(FVector::Right(), Tilt);
    }
}
