#include "Doors/MPressurePlate.h"

#include "Movers/MMover.h"
#include "Physics3D/Components/Physics3DComponents.h"

/** The log category of pressure plates */
static constexpr FLogCategory LogPressurePlate{"PressurePlate"};

void MPressurePlate::OnSetup()
{
    FBody3DEvents& Events = GetEntity().FindOrAddComponent<FBody3DEvents>();
    Events.OnTouchBegin.Add(this, &MPressurePlate::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &MPressurePlate::OnTouchEnd);
}

void MPressurePlate::OnStart()
{
    const MEntity Opened = Door.Resolve(GetWorld());
    if (!Opened.IsValid() || Opened.FindBehavior<MMover>() == nullptr)
    {
        FLog::Warning(LogPressurePlate, "The Pressure Plate on '{}' opens nothing. Set its Door to an entity with a Mover.",
            GetEntity().GetName());
    }
}

void MPressurePlate::OnFixedUpdate(float /*FixedDeltaTime*/)
{
    // Something that was destroyed on the plate never leaves it
    Pressing.RemoveAll([](const MEntity& Other)
    {
        return !Other.IsValid();
    });
    if (bOpen != Pressing.IsEmpty())
    {
        return;
    }
    bOpen = !bOpen;
    const MEntity Opened = Door.Resolve(GetWorld());
    MMover* const Mover = Opened.IsValid() ? Opened.FindBehavior<MMover>() : nullptr;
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

void MPressurePlate::OnTouchBegin(const FTouch3D& Touch)
{
    // The floor under the plate touches it too, and weighs nothing
    const FBody3DComponent* const Body = Touch.Other.FindComponent<FBody3DComponent>();
    if (Body != nullptr && Body->Type != EBody3DType::Static)
    {
        Pressing.AddUnique(Touch.Other);
    }
}

void MPressurePlate::OnTouchEnd(MEntity Other)
{
    Pressing.Remove(Other);
}
