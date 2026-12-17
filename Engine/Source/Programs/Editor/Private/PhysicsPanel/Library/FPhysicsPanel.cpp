#include "PhysicsPanel/Library/FPhysicsPanel.h"

#include "MEditor.h"
#include "Physics2D/MPhysics2D.h"
#include "Physics3D/MPhysics3D.h"
#include "Reflection/Library/FReflection.h"

FPhysicsPanelView FPhysicsPanel::GetView(const FPhysicsPanelData& Data, MEditor& Editor)
{
    FDebugBodies Found;
    const MWorld& World = Editor.GetShownWorld();
    if (const MPhysics3D* const Physics = World.FindSubsystem<MPhysics3D>())
    {
        Physics->AddDebugBodies(Found);
    }
    if (const MPhysics2D* const Physics = World.FindSubsystem<MPhysics2D>())
    {
        Physics->AddDebugBodies(Found);
    }
    const auto Matches = [&Data](MEntity Entity)
    {
        return Data.Search.IsEmpty() || FStringView(Entity.GetName()).Contains(Data.Search, ECaseSensitivity::Insensitive);
    };
    FPhysicsPanelView View;
    int32 Awake = 0;
    for (const FDebugBody& Body : Found.Bodies)
    {
        Awake += Body.bAwake ? 1 : 0;
        if ((Body.bAwake || !Data.bAwakeOnly) && Body.Entity.IsValid() && Matches(Body.Entity))
        {
            View.Bodies.Add(Body);
        }
    }
    for (const FDebugContact& Contact : Found.Contacts)
    {
        if (Contact.A.IsValid() && Contact.B.IsValid() && (Matches(Contact.A) || Matches(Contact.B)))
        {
            View.Contacts.Add(Contact);
        }
    }
    View.Summary = FString::Format("{} bodies, {} awake, {} contacts", Found.Bodies.Num(), Awake, Found.Contacts.Num());
    return View;
}

FPhysicsBodyView FPhysicsPanel::Describe(const FDebugBody& Body)
{
    return Body.b3D ? DescribeAs<FBody3DComponent, FCollider3DComponent>(Body.Entity, Body.bAwake, "3D")
                    : DescribeAs<FBody2DComponent, FCollider2DComponent>(Body.Entity, Body.bAwake, "2D");
}

template <typename BodyType, typename ColliderType>
FPhysicsBodyView FPhysicsPanel::DescribeAs(MEntity Entity, bool bAwake, FStringView Space)
{
    FPhysicsBodyView View;
    View.Type = "Static";
    View.Speed = "-";
    if (const BodyType* const Body = Entity.FindComponent<BodyType>())
    {
        const FEnumInfo& Types = FReflection::GetEnum<decltype(Body->Type)>();
        View.Type = Types.DisplayNames[Types.Find(static_cast<int64>(Body->Type))];
        if (Body->Type != decltype(Body->Type)::Static)
        {
            View.Speed = FString::Format("{:.0f}", Body->Velocity.Length());
            View.State = bAwake ? "Awake" : "Asleep";
        }
    }
    if (const ColliderType* const Collider = Entity.FindComponent<ColliderType>())
    {
        const FEnumInfo& Shapes = FReflection::GetEnum<decltype(Collider->Shape)>();
        View.Shape = FString::Format("{} {}", Shapes.DisplayNames[Shapes.Find(static_cast<int64>(Collider->Shape))], Space);
        if constexpr (requires { Collider->Layer; })
        {
            View.Layer = Collider->Layer;
        }
        View.State = Collider->bSensor ? FStringView("Sensor") : View.State;
    }
    return View;
}
