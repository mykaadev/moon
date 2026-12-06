#include "Comms/MDishSweep.h"

#include "Components/Data/Components.h"
#include "Math/Library/FMath.h"
#include "World/MWorld.h"

void MDishSweep::OnStart()
{
    Mount = FindPartChild(GetEntity(), "PART_Mount");
    Dish = Mount.IsValid() ? FindPartChild(Mount, "PART_Dish") : MEntity();
    MountRest = Mount.IsValid() ? Mount.Get<FTransformComponent>().Local.Rotation : FQuat::Identity();
    DishRest = Dish.IsValid() ? Dish.Get<FTransformComponent>().Local.Rotation : FQuat::Identity();
    Time = 0.0f;
}

void MDishSweep::OnUpdate(float DeltaTime)
{
    // Sines of time: the mount about up, the dish about the axle, which runs along right
    Time += DeltaTime;
    if (Mount.IsValid())
    {
        const float Pan = FMath::DegreesToRadians(PanRange) * FMath::Sin(2.0f * FMath::Pi * Time / PanPeriod);
        Mount.Edit<FTransformComponent>().Local.Rotation = MountRest * FQuat::FromAxisAngle(FVector::Up(), Pan);
    }
    if (Dish.IsValid())
    {
        const float Tilt = FMath::DegreesToRadians(TiltRange) * FMath::Sin(2.0f * FMath::Pi * Time / TiltPeriod);
        Dish.Edit<FTransformComponent>().Local.Rotation = DishRest * FQuat::FromAxisAngle(FVector::Right(), Tilt);
    }
}

MEntity MDishSweep::FindPartChild(MEntity Parent, FStringView Part)
{
    for (const MEntity Child : Parent.GetChildren())
    {
        const FStaticMeshComponent* const Mesh = Child.Find<FStaticMeshComponent>();
        if (Mesh != nullptr && Mesh->Part.Equals(Part, ECaseSensitivity::Insensitive))
        {
            return Child;
        }
    }
    return MEntity();
}
