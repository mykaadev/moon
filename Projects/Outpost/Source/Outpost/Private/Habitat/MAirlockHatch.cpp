#include "Habitat/MAirlockHatch.h"

#include "Components/Data/Components.h"
#include "Math/Library/FMath.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "World/MWorld.h"

void MAirlockHatch::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAdd<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &MAirlockHatch::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &MAirlockHatch::OnTouchEnd);
}

void MAirlockHatch::OnStart()
{
    const MEntity Parent = GetEntity().GetParent();
    Hatch = Parent.IsValid() ? Parent.FindPartChild("PART_Hatch") : MEntity();
    HatchRest = Hatch.IsValid() ? Hatch.Get<FTransformComponent>().Local.Rotation : FQuat::Identity();
    Angle = 0.0f;
}

void MAirlockHatch::OnUpdate(float DeltaTime)
{
    if (!Hatch.IsValid())
    {
        return;
    }
    // Toward open or shut at the swing speed, touching the hatch only while it moves
    const float Target = Inside > 0 ? FMath::Abs(OpenAngle) : 0.0f;
    const float Step = SwingSpeed * DeltaTime;
    const float Next = Angle < Target ? FMath::Min(Angle + Step, Target) : FMath::Max(Angle - Step, Target);
    if (Next == Angle)
    {
        return;
    }
    Angle = Next;
    const float Turn = FMath::DegreesToRadians(OpenAngle < 0.0f ? -Angle : Angle);
    Hatch.Edit<FTransformComponent>().Local.Rotation = HatchRest * FQuat::FromAxisAngle(FVector::Up(), Turn);
}

void MAirlockHatch::OnTouchBegin(const FTouch3D& Touch)
{
    if (OpensFor(Touch.Other))
    {
        ++Inside;
    }
}

void MAirlockHatch::OnTouchEnd(MEntity Other)
{
    if (OpensFor(Other))
    {
        Inside = FMath::Max(Inside - 1, 0);
    }
}

bool MAirlockHatch::OpensFor(MEntity Other) const
{
    const FCollider3DComponent* const Collider = Other.IsValid() ? Other.Find<FCollider3DComponent>() : nullptr;
    return Collider != nullptr && Collider->Layer == OpensForLayer;
}
