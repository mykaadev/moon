#include "DebugDraw/MDebugDraw.h"

#include "Components/Data/Components.h"
#include "Components/Data/Physics2DComponents.h"
#include "World/Library/FTopDownPlane.h"

MDebugDraw::MDebugDraw()
{
    // The colors of the debug drawing board
    AddCategory({.Name = FString(Colliders), .Label = "Static Colliders", .Group = "Physics", .Color = FColor::FromHex(0x7DCB9A)});
    AddCategory({.Name = FString(Bodies), .Label = "Moving Bodies", .Group = "Physics", .Color = FColor::FromHex(0x86A9F4)});
    AddCategory({.Name = FString(Triggers), .Label = "Triggers", .Group = "Physics", .Color = FColor::FromHex(0xE6B061)});
    AddCategory({.Name = FString(Contacts), .Label = "Contacts", .Group = "Physics", .Color = FColor::FromHex(0xEE7D86)});
    AddCategory({.Name = FString(Velocities), .Label = "Velocities", .Group = "Physics", .Color = FColor::FromHex(0xC2A6F4)});
}

void MDebugDraw::OnFixedUpdate(MWorld&, float)
{
    Shapes.SetNum(0);
}

void MDebugDraw::AddCategory(const FDebugCategory& Category)
{
    if (FindCategory(Category.Name) == nullptr)
    {
        Categories.Add(Category);
    }
}

const FDebugCategory* MDebugDraw::FindCategory(FStringView Name) const
{
    for (const FDebugCategory& Category : Categories)
    {
        if (Category.Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return &Category;
        }
    }
    return nullptr;
}

bool MDebugDraw::IsShown(FStringView Name) const
{
    for (const FString& On : Shown)
    {
        if (On.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return true;
        }
    }
    return false;
}

void MDebugDraw::SetShown(FStringView Name, bool bShown)
{
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        if (Shown[Index].Equals(Name, ECaseSensitivity::Insensitive))
        {
            if (!bShown)
            {
                Shown.RemoveAt(Index);
            }
            return;
        }
    }
    if (bShown)
    {
        Shown.Add(FString(Name).ToLower());
    }
}

FString MDebugDraw::GetShownList() const
{
    TArray<FString> Names = Shown;
    Names.Sort();
    return FString::Join(Names, ",");
}

void MDebugDraw::SetShownList(FStringView List)
{
    Shown.SetNum(0);
    for (const FString& Name : FString(List).Split(",", true))
    {
        const FString Trimmed(Name.View().TrimStartAndEnd());
        if (!Trimmed.IsEmpty())
        {
            SetShown(Trimmed, true);
        }
    }
}

void MDebugDraw::Add(FStringView Category, FDebugShape Shape)
{
    if (!IsShown(Category))
    {
        return;
    }
    const FDebugCategory* const Found = FindCategory(Category);
    Shape.Color = Found != nullptr ? Found->Color : FColor::White();
    Shapes.Add(Shape);
}

void MDebugDraw::Line(FStringView Category, FVector From, FVector To)
{
    FDebugShape Shape;
    Shape.Kind = EDebugShape::Line;
    Shape.From = From;
    Shape.To = To;
    Add(Category, Shape);
}

void MDebugDraw::Circle(FStringView Category, FVector Center, float Radius)
{
    FDebugShape Shape;
    Shape.Kind = EDebugShape::Circle;
    Shape.From = Center;
    Shape.Radius = Radius;
    Add(Category, Shape);
}

void MDebugDraw::Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation)
{
    FDebugShape Shape;
    Shape.Kind = EDebugShape::Box;
    Shape.From = Center;
    Shape.Size = Size;
    Shape.Rotation = Rotation;
    Add(Category, Shape);
}

void MDebugDraw::AddColliderShapes(MWorld& World, float Alpha, TArray<FDebugShape>& Out) const
{
    if (!IsShown(Colliders) && !IsShown(Bodies) && !IsShown(Triggers))
    {
        return;
    }
    World.Each<FCollider2DComponent, FTransformComponent>(
        [this, Alpha, &Out](MEntity Entity, const FCollider2DComponent& Collider, const FTransformComponent& Transform)
        {
            // A sensor is a trigger; a collider with a body that moves is a moving body; any other is static
            const FBody2DComponent* const Body = Entity.Find<FBody2DComponent>();
            const FStringView Category = Collider.bSensor ? Triggers : (Body != nullptr && Body->Type != EBody2DType::Static ? Bodies : Colliders);
            const FDebugCategory* const Found = FindCategory(Category);
            if (!IsShown(Category) || Found == nullptr || !Entity.IsActive())
            {
                return;
            }

            // The shape's center: its offset turns with the entity, X along its facing and Y to its left
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            const float Angle = FTopDownPlane::ToPlaneAngle(Blended.Rotation);
            const float Cosine = FMath::Cos(Angle);
            const float Sine = FMath::Sin(Angle);
            const FVector2 Offset{Collider.Offset.X * Cosine - Collider.Offset.Y * Sine, Collider.Offset.X * Sine + Collider.Offset.Y * Cosine};
            FDebugShape Shape;
            Shape.Kind = Collider.Shape == ECollider2DShape::Circle ? EDebugShape::Circle : EDebugShape::Box;
            Shape.From = FTopDownPlane::FromPlane(FTopDownPlane::ToPlane(Blended.Location) + Offset, Blended.Location.Z);
            Shape.Radius = Collider.Radius;
            Shape.Size = Collider.Size;
            Shape.Rotation = Blended.Rotation;
            Shape.Color = Found->Color;
            Out.Add(Shape);
        });
}
