#include "Physics2D/Library/FPhysics2DDebug.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Physics2D/Physics2DTypes.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

/** How long a contact stays drawn, in seconds, so a bump that lasts one step can be seen */
static constexpr float ContactDrawTime = 0.5f;

void FPhysics2DDebug::AddColliderShapes(const MDebugDraw& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(MDebugCategories::Colliders) && !Debug.IsShown(MDebugCategories::Bodies) && !Debug.IsShown(MDebugCategories::Triggers))
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    World.Each<FCollider2DComponent, FTransformComponent>(
        [&Debug, Alpha, &Out, Plane](
            MEntity Entity, const FCollider2DComponent& Collider, const FTransformComponent& Transform)
    {
        // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
        const FBody2DComponent* const Body = Entity.FindComponent<FBody2DComponent>();
        const FStringView Category =
            Collider.bSensor ? MDebugCategories::Triggers : (Body != nullptr && Body->Type != EBody2DType::Static ? MDebugCategories::Bodies : MDebugCategories::Colliders);
        const FDebugCategory* const Found = Debug.FindCategory(Category);
        if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
        {
            return;
        }

        // The shape's center: its offset turns with the entity, X along its facing and Y to its left
        const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        const FVector2 Offset = Collider.Offset.Rotated(Plane.ToPlaneAngle(Blended.Rotation));
        FDebugShape Shape;
        Shape.Type = Collider.Shape == ECollider2DShape::Circle ? EDebugShape::Circle : EDebugShape::Box;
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
    Debug.Circle(MDebugCategories::Contacts, Point, 6.0f, ContactDrawTime);
    Debug.Line(MDebugCategories::Contacts, Point, Along, ContactDrawTime);
}

void FPhysics2DDebug::DrawVelocity(
    MDebugDraw& Debug, const FScenePlane& Plane, const FVector& Location, FVector2 Velocity)
{
    const FVector2 Position = Plane.ToPlane(Location);
    Debug.Line(MDebugCategories::Velocities, Location, Plane.FromPlane(Position + Velocity * 0.25f, Plane.GetDepth(Location)));
}
