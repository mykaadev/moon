#include "Debug/MDebugDraw.h"

#include "Components/Data/Components.h"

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
