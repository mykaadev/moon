#include "Physics3D/Debug/FPhysics3DDebug.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "World/MWorld.h"

/** The straight pieces a circle is drawn with */
static constexpr int32 CircleSegments = 24;

void FPhysics3DDebug::AddCategories(MDebugDraw& Debug)
{
    Debug.AddCategory({.Name = FString(Colliders), .Label = "Static Colliders", .Group = "Physics", .Color = FColor::FromHex(0x7DCB9A)});
    Debug.AddCategory({.Name = FString(Bodies), .Label = "Moving Bodies", .Group = "Physics", .Color = FColor::FromHex(0x86A9F4)});
    Debug.AddCategory({.Name = FString(Triggers), .Label = "Triggers", .Group = "Physics", .Color = FColor::FromHex(0xE6B061)});
    Debug.AddCategory({.Name = FString(Contacts), .Label = "Contacts", .Group = "Physics", .Color = FColor::FromHex(0xEE7D86)});
    Debug.AddCategory({.Name = FString(Velocities), .Label = "Velocities", .Group = "Physics", .Color = FColor::FromHex(0xC2A6F4)});
}

void FPhysics3DDebug::AddLine(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To)
{
    FDebugShape Shape;
    Shape.Kind = EDebugShape::Line3D;
    Shape.From = From;
    Shape.To = To;
    Shape.Color = Color;
    Out.Add(Shape);
}

void FPhysics3DDebug::AddCircle(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A, const FVector& B, float Radius)
{
    FVector Last = Center + A * Radius;
    for (int32 Segment = 1; Segment <= CircleSegments; ++Segment)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Segment) / static_cast<float>(CircleSegments);
        const FVector Next = Center + (A * FMath::Cos(Angle) + B * FMath::Sin(Angle)) * Radius;
        AddLine(Out, Color, Last, Next);
        Last = Next;
    }
}

void FPhysics3DDebug::AddBox(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation)
{
    // Corner I has the high side along X when bit 0 is set, along Y for bit 1, along Z for bit 2;
    // an edge joins two corners that differ in one bit
    FVector Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector Half{(Corner & 1) != 0 ? Size.X * 0.5f : -Size.X * 0.5f, (Corner & 2) != 0 ? Size.Y * 0.5f : -Size.Y * 0.5f, (Corner & 4) != 0 ? Size.Z * 0.5f : -Size.Z * 0.5f};
        Corners[Corner] = Center + Rotation.RotateVector(Half);
    }
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        for (const int32 Bit : {1, 2, 4})
        {
            if ((Corner & Bit) == 0)
            {
                AddLine(Out, Color, Corners[Corner], Corners[Corner | Bit]);
            }
        }
    }
}

void FPhysics3DDebug::AddColliderShapes(const MDebugDraw& Debug, MWorld& World, float Alpha, TArray<FDebugShape>& Out)
{
    if (!Debug.IsShown(Colliders) && !Debug.IsShown(Bodies) && !Debug.IsShown(Triggers))
    {
        return;
    }
    const MPhysics3D* const Physics = World.GetSubsystem<MPhysics3D>();
    World.Each<FCollider3DComponent, FTransformComponent>(
        [&Debug, Alpha, &Out, Physics](MEntity Entity, const FCollider3DComponent& Collider, const FTransformComponent& Transform)
        {
            // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
            const FBody3DComponent* const Body = Entity.Find<FBody3DComponent>();
            const bool bMoving = Body != nullptr && Body->Type != EBody3DType::Static && Collider.Shape != ECollider3DShape::HeightField;
            const FStringView Category = Collider.bSensor ? Triggers : (bMoving ? Bodies : Colliders);
            const FDebugCategory* const Found = Debug.FindCategory(Category);
            if (!Debug.IsShown(Category) || Found == nullptr || !Entity.IsActive())
            {
                return;
            }

            // The shape turns with the entity: X along its forward axis, Y to its right, Z up
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            const FQuat Rotation = Blended.Rotation;
            const FVector Forward = Rotation.RotateVector(FVector::Forward());
            const FVector Right = Rotation.RotateVector(FVector::Right());
            const FVector Up = Rotation.RotateVector(FVector::Up());
            const FVector Center = Blended.Location + Rotation.RotateVector(Collider.Offset);
            const FColor Color = Found->Color;
            switch (Collider.Shape)
            {
                case ECollider3DShape::Sphere:
                    AddCircle(Out, Color, Center, Forward, Right, Collider.Radius);
                    AddCircle(Out, Color, Center, Forward, Up, Collider.Radius);
                    AddCircle(Out, Color, Center, Right, Up, Collider.Radius);
                    return;
                case ECollider3DShape::Box:
                    AddBox(Out, Color, Center, Collider.Size, Rotation);
                    return;
                case ECollider3DShape::Capsule:
                {
                    // A ring at each end and four lines between, with a ring across each end's ball
                    const FVector Reach = Up * FMath::Max(Collider.Height * 0.5f - Collider.Radius, 0.0f);
                    for (const FVector End : {Center - Reach, Center + Reach})
                    {
                        AddCircle(Out, Color, End, Forward, Right, Collider.Radius);
                        AddCircle(Out, Color, End, Forward, Up, Collider.Radius);
                        AddCircle(Out, Color, End, Right, Up, Collider.Radius);
                    }
                    for (const FVector Side : {Forward, -Forward, Right, -Right})
                    {
                        AddLine(Out, Color, Center - Reach + Side * Collider.Radius, Center + Reach + Side * Collider.Radius);
                    }
                    return;
                }
                case ECollider3DShape::ConvexHull:
                case ECollider3DShape::HeightField:
                {
                    // The physics' own outline, made in the entity's space
                    const TArrayView<const FVector> Outline = Physics != nullptr ? Physics->GetOutline(Entity) : TArrayView<const FVector>();
                    for (int32 Index = 0; Index + 1 < Outline.Num(); Index += 2)
                    {
                        AddLine(Out, Color, Blended.Location + Rotation.RotateVector(Outline[Index]), Blended.Location + Rotation.RotateVector(Outline[Index + 1]));
                    }
                    if (Outline.Num() == 0 && Collider.Shape == ECollider3DShape::HeightField)
                    {
                        const float Middle = (Collider.HeightRange.X + Collider.HeightRange.Y) * 0.5f;
                        const FVector Size{Collider.Size.X, Collider.Size.Y, FMath::Max(Collider.HeightRange.Y - Collider.HeightRange.X, 0.0f)};
                        AddBox(Out, Color, Center + Up * Middle, Size, Rotation);
                    }
                    return;
                }
            }
        });
}
