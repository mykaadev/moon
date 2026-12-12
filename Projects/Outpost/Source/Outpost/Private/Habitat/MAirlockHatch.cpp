#include "Habitat/MAirlockHatch.h"

#include "Components/Data/Components.h"
#include "Math/Library/FMath.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "World/MWorld.h"

void MAirlockHatch::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &MAirlockHatch::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &MAirlockHatch::OnTouchEnd);
}

void MAirlockHatch::OnStart()
{
    const MEntity Parent = GetEntity().GetParent();
    Hatch = Parent.IsValid() ? Parent.FindPartChild("PART_Hatch") : MEntity();
    HatchRest = Hatch.IsValid() ? Hatch.GetComponent<FTransformComponent>().Local.Rotation : FQuat::Identity();
    Angle = 0.0f;
}

void MAirlockHatch::OnUpdate(float DeltaTime)
{
    if (!Hatch.IsValid())
    {
        return;
    }
    // A vehicle destroyed inside the sensor never leaves it, so it stops counting once gone
    Inside.RemoveAll([](const MEntity& Other)
    {
        return !Other.IsValid();
    });

    // Toward open or shut at the swing speed, touching the hatch only while it moves
    const float Target = Inside.IsEmpty() ? 0.0f : OpenAngle;
    const float Step = SwingSpeed * DeltaTime;
    const float Next = Angle < Target ? FMath::Min(Angle + Step, Target) : FMath::Max(Angle - Step, Target);
    if (Next == Angle)
    {
        return;
    }
    Angle = Next;
    Hatch.EditComponent<FTransformComponent>().Local.Rotation =
        HatchRest * FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(Angle));
}

void MAirlockHatch::OnTouchBegin(const FTouch3D& Touch)
{
    if (OpensFor(Touch.Other) && !Inside.Contains(Touch.Other))
    {
        Inside.Add(Touch.Other);
    }
}

void MAirlockHatch::OnTouchEnd(MEntity Other)
{
    Inside.Remove(Other);
}

bool MAirlockHatch::OpensFor(MEntity Other) const
{
    const FCollider3DComponent* const Collider = Other.IsValid() ? Other.FindComponent<FCollider3DComponent>() : nullptr;
    return Collider != nullptr && Collider->Layer == OpensForLayer;
}
