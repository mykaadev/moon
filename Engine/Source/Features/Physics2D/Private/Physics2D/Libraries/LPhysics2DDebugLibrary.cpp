#include "Physics2D/Libraries/LPhysics2DDebugLibrary.h"

#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Components/CJoint2DComponent.h"
#include "Physics2D/Components/COutlines2DComponent.h"
#include "Physics2D/Types/Physics2DTypes.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDrawDebugLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

/** How long a contact stays drawn, in seconds, so a bump that lasts one step can be seen */
static constexpr float ContactDrawTime = 0.5f;

/** The radius of the ring that shows a hinge, in centimeters */
static constexpr float HingeRadius = 10.0f;

void LPhysics2DDebugLibrary::AddColliderShapes(const SDebugDrawSubsystem& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(MDebugCategoryRegistry::Colliders) && !Debug.IsShown(MDebugCategoryRegistry::Bodies) && !Debug.IsShown(MDebugCategoryRegistry::Triggers))
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    World.Each<CCollider2DComponent, CTransformComponent>(
        [&Debug, Alpha, &Out, Plane](
            FEntity Entity, const CCollider2DComponent& Collider, const CTransformComponent& Transform)
    {
        // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
        const CBody2DComponent* const Body = Entity.FindComponent<CBody2DComponent>();
        const FStringView Category =
            Collider.bSensor ? MDebugCategoryRegistry::Triggers : (Body != nullptr && Body->Type != EBody2DType::Static ? MDebugCategoryRegistry::Bodies : MDebugCategoryRegistry::Colliders);
        const FDebugCategory* const Found = Debug.FindCategory(Category);
        if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
        {
            return;
        }

        // The shape's center: its offset turns with the entity, X along its facing and Y to its left
        const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        const float Angle = Plane.ToPlaneAngle(Blended.Rotation);
        const FVector2 Offset = Collider.Offset.Rotated(Angle);
        FDebugShape Shape;
        if (Collider.Shape == ECollider2DShape::Polygon)
        {
            Shape.Type = EDebugShape::Line;
            Shape.Color = Found->Color;
            const auto GetCorner = [&](int32 Index)
            {
                const FVector2 Point = Collider.Points[Index % Collider.Points.Num()];
                return Plane.FromPlane(Plane.ToPlane(Blended.Location) + Point.Rotated(Angle), Plane.GetDepth(Blended.Location));
            };
            for (int32 Index = 0; Index < Collider.Points.Num(); ++Index)
            {
                Shape.From = GetCorner(Index);
                Shape.To = GetCorner(Index + 1);
                Out.Add(Shape);
            }
            return;
        }
        Shape.Type = Collider.Shape == ECollider2DShape::Box ? EDebugShape::Box : EDebugShape::Circle;
        Shape.From = Plane.FromPlane(Plane.ToPlane(Blended.Location) + Offset, Plane.GetDepth(Blended.Location));
        Shape.Radius = Collider.Radius;
        Shape.Size = Collider.Size;
        Shape.Rotation = Blended.Rotation;
        Shape.Color = Found->Color;
        if (Collider.GetHalfLine() <= 0.0f)
        {
            Out.Add(Shape);
            return;
        }

        // A capsule is the circles of its ends and the lines between them
        const FVector Up = Plane.FromPlane(FVector2(0.0f, Collider.GetHalfLine()).Rotated(Angle));
        const FVector Side = Plane.FromPlane(FVector2(Collider.Radius, 0.0f).Rotated(Angle));
        const FVector Middle = Shape.From;
        for (const float Sign : {-1.0f, 1.0f})
        {
            Shape.Type = EDebugShape::Circle;
            Shape.From = Middle + Up * Sign;
            Out.Add(Shape);
            Shape.Type = EDebugShape::Line;
            Shape.From = Middle + Side * Sign - Up;
            Shape.To = Middle + Side * Sign + Up;
            Out.Add(Shape);
        }
    });
}

void LPhysics2DDebugLibrary::AddOutlineShapes(const SDebugDrawSubsystem& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(MDebugCategoryRegistry::Colliders) && !Debug.IsShown(MDebugCategoryRegistry::Bodies))
    {
        return;
    }
    const FScenePlane Plane = FScenePlane::Of(World);
    World.Each<COutlines2DComponent, CTransformComponent>(
        [&Debug, &World, Alpha, &Out, Plane](FEntity Entity, const COutlines2DComponent& Outlines, const CTransformComponent& Transform)
    {
        const CBody2DComponent* const Body = Entity.FindComponent<CBody2DComponent>();
        const FStringView Category = Body != nullptr && Body->Type != EBody2DType::Static ? MDebugCategoryRegistry::Bodies : MDebugCategoryRegistry::Colliders;
        const FDebugCategory* const Found = Debug.FindCategory(Category);
        if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
        {
            return;
        }
        const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        const float Angle = Plane.ToPlaneAngle(Blended.Rotation);
        const auto GetPlace = [&](FVector2 Point)
        {
            return Plane.FromPlane(Plane.ToPlane(Blended.Location) + Point.Rotated(Angle), Plane.GetDepth(Blended.Location));
        };
        FDebugShape Shape;
        Shape.Type = EDebugShape::Line;
        Shape.Color = Found->Color;
        for (const TSharedPtr<const FOutline2D>& Piece : Outlines.Pieces)
        {
            // Large ground has many sides, and only those in view are worth a line
            if (!Piece.IsValid() || !World.GetViews().MaySee(GetPlace((Piece->Min + Piece->Max) * 0.5f), (Piece->Max - Piece->Min).Length() * 0.5f))
            {
                continue;
            }
            for (const FOutlineSide2D& Side : Piece->Sides)
            {
                Shape.From = GetPlace(Side.From);
                Shape.To = GetPlace(Side.To);
                Out.Add(Shape);
            }
        }
    });
}

void LPhysics2DDebugLibrary::AddJointShapes(const SDebugDrawSubsystem& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    const FDebugCategory* const Moving = Debug.FindCategory(MDebugCategoryRegistry::Bodies);
    if (!Debug.IsShown(MDebugCategoryRegistry::Bodies) || Moving == nullptr)
    {
        return;
    }
    World.Each<CJoint2DComponent, CTransformComponent>(
        [&World, Alpha, &Out, Moving](FEntity Entity, const CJoint2DComponent& Joint, const CTransformComponent& Transform)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        FDebugShape Shape;
        Shape.Color = Moving->Color;
        Shape.From = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha).Location;
        const FEntity Other = Joint.Other.IsSet() ? Joint.Other.Resolve(World) : Entity.GetParent();
        if (const CTransformComponent* const Held = Other.IsValid() ? Other.FindComponent<CTransformComponent>() : nullptr)
        {
            Shape.Type = EDebugShape::Line;
            Shape.To = FTransform::Blend(Held->PreviousWorld, Held->World, Alpha).Location;
            Out.Add(Shape);
        }
        if (Joint.Type == EJoint2DType::Hinge)
        {
            Shape.Type = EDebugShape::Circle;
            Shape.Radius = HingeRadius;
            Out.Add(Shape);
        }
    });
}

void LPhysics2DDebugLibrary::DrawContact(MWorld& World, const FScenePlane& Plane, const FContact2D& Contact)
{
    const FVector Point = Plane.FromPlane(Contact.Point);
    const FVector Along = Plane.FromPlane(Contact.Point + Contact.Normal * 30.0f);
    FDebugStyle Style;
    Style.Category = MDebugCategoryRegistry::Contacts;
    Style.Seconds = ContactDrawTime;
    LDrawDebugLibrary::Circle2D(World, Point, 6.0f, Style);
    LDrawDebugLibrary::Line2D(World, Point, Along, Style);
}

void LPhysics2DDebugLibrary::DrawVelocity(
    MWorld& World, const FScenePlane& Plane, const FVector& Location, FVector2 Velocity)
{
    const FVector2 Position = Plane.ToPlane(Location);
    FDebugStyle Style;
    Style.Category = MDebugCategoryRegistry::Velocities;
    LDrawDebugLibrary::Line2D(World, Location, Plane.FromPlane(Position + Velocity * 0.25f, Plane.GetDepth(Location)), Style);
}
