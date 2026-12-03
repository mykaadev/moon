#include "Physics2D/Debug/FPhysics2DDebug.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

void FPhysics2DDebug::AddCategories(MDebugDraw& Debug)
{
    Debug.AddCategory({.Name = FString(Colliders), .Label = "Static Colliders", .Group = "Physics", .Color = FColor::FromHex(0x7DCB9A)});
    Debug.AddCategory({.Name = FString(Bodies), .Label = "Moving Bodies", .Group = "Physics", .Color = FColor::FromHex(0x86A9F4)});
    Debug.AddCategory({.Name = FString(Triggers), .Label = "Triggers", .Group = "Physics", .Color = FColor::FromHex(0xE6B061)});
    Debug.AddCategory({.Name = FString(Contacts), .Label = "Contacts", .Group = "Physics", .Color = FColor::FromHex(0xEE7D86)});
    Debug.AddCategory({.Name = FString(Velocities), .Label = "Velocities", .Group = "Physics", .Color = FColor::FromHex(0xC2A6F4)});
}

void FPhysics2DDebug::AddColliderShapes(const MDebugDraw& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(Colliders) && !Debug.IsShown(Bodies) && !Debug.IsShown(Triggers))
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    World.Each<FCollider2DComponent, FTransformComponent>(
        [&Debug, Alpha, &Out, Plane](MEntity Entity, const FCollider2DComponent& Collider, const FTransformComponent& Transform)
        {
            // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
            const FBody2DComponent* const Body = Entity.Find<FBody2DComponent>();
            const FStringView Category = Collider.bSensor ? Triggers : (Body != nullptr && Body->Type != EBody2DType::Static ? Bodies : Colliders);
            const FDebugCategory* const Found = Debug.FindCategory(Category);
            if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
            {
                return;
            }

            // The shape's center: its offset turns with the entity, X along its facing and Y to its left
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            const float Angle = Plane.ToPlaneAngle(Blended.Rotation);
            const float Cosine = FMath::Cos(Angle);
            const float Sine = FMath::Sin(Angle);
            const FVector2 Offset{Collider.Offset.X * Cosine - Collider.Offset.Y * Sine, Collider.Offset.X * Sine + Collider.Offset.Y * Cosine};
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
