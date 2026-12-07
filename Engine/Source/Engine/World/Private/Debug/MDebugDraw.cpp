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
    if (FindCategory(Category.Name) != nullptr)
    {
        return;
    }
    Categories.Add(Category);
    if (Category.bMode && Mode.IsEmpty())
    {
        Mode = Category.Name.ToLower();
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
    if (Mode.Equals(Name, ECaseSensitivity::Insensitive))
    {
        return true;
    }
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
    const FDebugCategory* const Found = FindCategory(Name);
    if (Found != nullptr && Found->bMode)
    {
        if (bShown)
        {
            Mode = Found->Name.ToLower();
        }
        else if (Mode.Equals(Name, ECaseSensitivity::Insensitive))
        {
            // Back to the first mode, the view as it normally looks
            for (const FDebugCategory& Category : Categories)
            {
                if (Category.bMode)
                {
                    Mode = Category.Name.ToLower();
                    break;
                }
            }
        }
        return;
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

void MDebugDraw::SetAllShown(bool bShown)
{
    for (const FDebugCategory& Category : Categories)
    {
        if (!Category.bMode)
        {
            SetShown(Category.Name, bShown);
        }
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
        const FDebugCategory* const Found = FindCategory(Trimmed);
        if (!Trimmed.IsEmpty() && (Found == nullptr || !Found->bMode))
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
