#include "Playground/Doors/Behaviors/BPressurePlateBehavior.h"

#include "Gameplay/Movers/Behaviors/BMoverBehavior.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"

/** The log category of pressure plates */
static constexpr FLogCategory LogPressurePlate("PressurePlate");

void BPressurePlateBehavior::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &BPressurePlateBehavior::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &BPressurePlateBehavior::OnTouchEnd);
}

void BPressurePlateBehavior::OnStart()
{
    const FEntity Opened = Door.Resolve(GetWorld());
    if (!Opened.IsValid() || Opened.FindBehavior<BMoverBehavior>() == nullptr)
    {
        LLogLibrary::Warning(LogPressurePlate, "The Pressure Plate on '{}' opens nothing. Set its Door to an entity with a Mover.",
            GetEntity().GetName());
    }
}

void BPressurePlateBehavior::OnFixedUpdate(float /*FixedDeltaTime*/)
{
    // Something that was destroyed on the plate never leaves it
    Pressing.RemoveAll([](const FEntity& Other)
    {
        return !Other.IsValid();
    });
    if (bOpen != Pressing.IsEmpty())
    {
        return;
    }
    bOpen = !bOpen;
    const FEntity Opened = Door.Resolve(GetWorld());
    BMoverBehavior* const Mover = Opened.IsValid() ? Opened.FindBehavior<BMoverBehavior>() : nullptr;
    if (Mover == nullptr)
    {
        return;
    }
    if (bOpen)
    {
        Mover->GoToEnd();
    }
    else
    {
        Mover->GoToStart();
    }
}

void BPressurePlateBehavior::OnTouchBegin(const FTouch3D& Touch)
{
    // The floor under the plate touches it too, and weighs nothing
    const CBody3DComponent* const Body = Touch.Other.FindComponent<CBody3DComponent>();
    if (Body != nullptr && Body->Type != EBody3DType::Static)
    {
        Pressing.AddUnique(Touch.Other);
    }
}

void BPressurePlateBehavior::OnTouchEnd(FEntity Other)
{
    Pressing.Remove(Other);
}
