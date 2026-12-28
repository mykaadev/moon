#include "Editor/PhysicsPanel/Libraries/LPhysicsPanelLibrary.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Objects/MWorld.h"

FPhysicsPanelView LPhysicsPanelLibrary::GetView(const FPhysicsPanelData& Data, MEditor& Editor)
{
    FDebugBodies Found;
    const MWorld& World = Editor.GetShownWorld();
    if (const SPhysics3DSubsystem* const Physics = World.FindSubsystem<SPhysics3DSubsystem>())
    {
        Physics->AddDebugBodies(Found);
    }
    if (const SPhysics2DSubsystem* const Physics = World.FindSubsystem<SPhysics2DSubsystem>())
    {
        Physics->AddDebugBodies(Found);
    }
    const auto Matches = [&Data](FEntity Entity)
    {
        return LTextSearchLibrary::Matches(Data.Search, {Entity.GetName()});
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
    if (!Found.Bodies.IsEmpty())
    {
        View.Summary = FString::Format("{} bodies, {} awake, {} contacts", Found.Bodies.Num(), Awake, Found.Contacts.Num());
    }
    return View;
}

FPhysicsBodyView LPhysicsPanelLibrary::Describe(const FDebugBody& Body)
{
    return Body.b3D ? DescribeAs<CBody3DComponent, CCollider3DComponent>(Body.Entity, Body.bAwake, "3D")
                    : DescribeAs<CBody2DComponent, CCollider2DComponent>(Body.Entity, Body.bAwake, "2D");
}

template <typename BodyType, typename ColliderType>
FPhysicsBodyView LPhysicsPanelLibrary::DescribeAs(FEntity Entity, bool bAwake, FStringView Space)
{
    FPhysicsBodyView View;
    View.Type = "Static";
    View.Speed = "-";
    if (const BodyType* const Body = Entity.FindComponent<BodyType>())
    {
        const FEnumInfo& Types = LReflectionLibrary::GetEnum<decltype(Body->Type)>();
        View.Type = Types.DisplayNames[Types.Find(static_cast<int64>(Body->Type))];
        if (Body->Type != decltype(Body->Type)::Static)
        {
            View.Speed = FString::Format("{:.0f}", Body->Velocity.Length());
            View.State = bAwake ? "Awake" : "Asleep";
        }
    }
    if (const ColliderType* const Collider = Entity.FindComponent<ColliderType>())
    {
        const FEnumInfo& Shapes = LReflectionLibrary::GetEnum<decltype(Collider->Shape)>();
        View.Shape = FString::Format("{} {}", Shapes.DisplayNames[Shapes.Find(static_cast<int64>(Collider->Shape))], Space);
        if constexpr (requires { Collider->Layer; })
        {
            View.Layer = Collider->Layer;
        }
        View.State = Collider->bSensor ? FStringView("Sensor") : View.State;
    }
    return View;
}
