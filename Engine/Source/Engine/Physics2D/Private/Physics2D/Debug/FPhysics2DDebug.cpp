#include "Physics2D/Debug/FPhysics2DDebug.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Physics2D/Physics2DTypes.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

/** How long a contact stays drawn, in seconds, so a bump that lasts one step can be seen */
static constexpr float ContactDrawTime = 0.5f;

void FPhysics2DDebug::RegisterCategories(MDebugCategories& Categories)
{
    Categories.Register({.Name = FString(Colliders),
        .Label = "Static Colliders",
        .Group = "Physics",
        .Color = FColor::FromHex(0x7DCB9A)});
    Categories.Register(
        {.Name = FString(Bodies), .Label = "Moving Bodies", .Group = "Physics", .Color = FColor::FromHex(0x86A9F4)});
    Categories.Register(
        {.Name = FString(Triggers), .Label = "Triggers", .Group = "Physics", .Color = FColor::FromHex(0xE6B061)});
    Categories.Register(
        {.Name = FString(Contacts), .Label = "Contacts", .Group = "Physics", .Color = FColor::FromHex(0xEE7D86)});
    Categories.Register(
        {.Name = FString(Velocities), .Label = "Velocities", .Group = "Physics", .Color = FColor::FromHex(0xC2A6F4)});
}

void FPhysics2DDebug::AddColliderShapes(const MDebugDraw& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(Colliders) && !Debug.IsShown(Bodies) && !Debug.IsShown(Triggers))
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    World.Each<FCollider2DComponent, FTransformComponent>(
        [&Debug, Alpha, &Out, Plane](
            MEntity Entity, const FCollider2DComponent& Collider, const FTransformComponent& Transform)
    {
        // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
        const FBody2DComponent* const Body = Entity.Find<FBody2DComponent>();
        const FStringView Category =
            Collider.bSensor ? Triggers : (Body != nullptr && Body->Type != EBody2DType::Static ? Bodies : Colliders);
        const FDebugCategory* const Found = Debug.FindCategory(Category);
        if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
        {
            return;
        }

        // The shape's center: its offset turns with the entity, X along its facing and Y to its left
        const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        const FVector2 Offset = Collider.Offset.Rotated(Plane.ToPlaneAngle(Blended.Rotation));
        FDebugShape Shape;
        Shape.Kind = Collider.Shape == ECollider2DShape::Circle ? EDebugShape::Circle : EDebugShape::Box;
        Shape.From = Plane.FromPlane(Plane.ToPlane(Blended.Location) + Offset, Plane.GetDepth(Blended.Location));
        Shape.Radius = Collider.Radius;
        Shape.Size = Collider.Size;
        Shape.Rotation = Blended.Rotation;
        Shape.Color = Found->Color;
        Out.Add(Shape);
    });
}

void FPhysics2DDebug::DrawContact(MDebugDraw& Debug, const FScenePlane& Plane, const FContact2D& Contact)
{
    const FVector Point = Plane.FromPlane(Contact.Point);
    const FVector Along = Plane.FromPlane(Contact.Point + Contact.Normal * 30.0f);
    Debug.Circle(Contacts, Point, 6.0f, ContactDrawTime);
    Debug.Line(Contacts, Point, Along, ContactDrawTime);
}

void FPhysics2DDebug::DrawVelocity(
    MDebugDraw& Debug, const FScenePlane& Plane, const FVector& Location, FVector2 Velocity)
{
    const FVector2 Position = Plane.ToPlane(Location);
    Debug.Line(Velocities, Location, Plane.FromPlane(Position + Velocity * 0.25f, Plane.GetDepth(Location)));
}
