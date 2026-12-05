#include "Debug/MDebugDraw.h"

#include "Components/Data/Components.h"

void MDebugDraw::OnFixedUpdate(MWorld&, float FixedDeltaTime)
{
    int32 Kept = 0;
    for (int32 Index = 0; Index < Shapes.Num(); ++Index)
    {
        if (Shapes[Index].SecondsLeft > 0.0f)
        {
            Shapes[Index].SecondsLeft -= FixedDeltaTime;
            if (Kept != Index)
            {
                Shapes[Kept] = MoveTemp(Shapes[Index]);
            }
            ++Kept;
        }
    }
    Shapes.SetNum(Kept);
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
    if (bShown && IsMode(Name))
    {
        Shown.RemoveAll([this, Name](const FString& On)
        {
            return IsMode(On) && !On.Equals(Name, ECaseSensitivity::Insensitive);
        });
    }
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

FString MDebugDraw::GetMode() const
{
    for (const FString& On : Shown)
    {
        if (IsMode(On))
        {
            return On;
        }
    }
    return FString(DefaultMode);
}

FString MDebugDraw::GetShownList() const
{
    TArray<FString> Names;
    for (const FString& On : Shown)
    {
        if (!IsMode(On))
        {
            Names.Add(On);
        }
    }
    Names.Sort();
    return FString::Join(Names, ",");
}

void MDebugDraw::SetShownList(FStringView List)
{
    Shown.RemoveAll([this](const FString& On)
    {
        return !IsMode(On);
    });
    for (const FString& Name : FString(List).Split(",", true))
    {
        const FString Trimmed(Name.View().TrimStartAndEnd());
        if (!Trimmed.IsEmpty() && !IsMode(Trimmed))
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
    Shapes.Add(MoveTemp(Shape));
}

bool MDebugDraw::IsMode(FStringView Name) const
{
    const FDebugCategory* const Found = FindCategory(Name);
    return Found != nullptr && Found->bMode;
}

void MDebugDraw::Line(FStringView Category, FVector From, FVector To, float Seconds)
{
    FDebugShape Shape;
    Shape.SecondsLeft = Seconds;
    Shape.Kind = EDebugShape::Line;
    Shape.From = From;
    Shape.To = To;
    Add(Category, Shape);
}

void MDebugDraw::Line3D(FStringView Category, FVector From, FVector To, float Seconds, float Thickness, bool bOnTop)
{
    FDebugShape Shape;
    Shape.SecondsLeft = Seconds;
    Shape.Kind = EDebugShape::Line3D;
    Shape.From = From;
    Shape.To = To;
    Shape.Thickness = Thickness;
    Shape.bOnTop = bOnTop;
    Add(Category, Shape);
}

void MDebugDraw::Point3D(FStringView Category, FVector At, float Seconds, float Size, bool bOnTop)
{
    FDebugShape Shape;
    Shape.SecondsLeft = Seconds;
    Shape.Kind = EDebugShape::Point3D;
    Shape.From = At;
    Shape.Thickness = Size;
    Shape.bOnTop = bOnTop;
    Add(Category, Shape);
}

void MDebugDraw::Circle(FStringView Category, FVector Center, float Radius, float Seconds)
{
    FDebugShape Shape;
    Shape.SecondsLeft = Seconds;
    Shape.Kind = EDebugShape::Circle;
    Shape.From = Center;
    Shape.Radius = Radius;
    Add(Category, Shape);
}

void MDebugDraw::Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation, float Seconds)
{
    FDebugShape Shape;
    Shape.SecondsLeft = Seconds;
    Shape.Kind = EDebugShape::Box;
    Shape.From = Center;
    Shape.Size = Size;
    Shape.Rotation = Rotation;
    Add(Category, Shape);
}

void MDebugDraw::Text(FStringView Category, FVector At, FStringView Words, float Seconds)
{
    FDebugShape Shape;
    Shape.SecondsLeft = Seconds;
    Shape.Kind = EDebugShape::Text;
    Shape.From = At;
    Shape.Text = FString(Words);
    Add(Category, MoveTemp(Shape));
}
