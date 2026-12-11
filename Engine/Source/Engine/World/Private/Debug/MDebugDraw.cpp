#include "Debug/MDebugDraw.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"

void MDebugDraw::OnFixedUpdate(MWorld&, float FixedDeltaTime)
{
    // Written as "not above zero", so a shape whose time is not a number goes too
    Shapes.RemoveAll([](const FDebugShape& Shape)
    {
        return !(Shape.SecondsLeft > 0.0f);
    });
    for (FDebugShape& Shape : Shapes)
    {
        Shape.SecondsLeft -= FixedDeltaTime;
    }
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

void MDebugDraw::AddCategories(const MDebugCategories& Registered)
{
    for (const FDebugCategory& Category : Registered.GetAll())
    {
        AddCategory(Category);
    }
}

const FDebugCategory* MDebugDraw::FindCategory(FStringView Name) const
{
    return Categories.FindByPredicate([Name](const FDebugCategory& Category)
    {
        return Category.Name.Equals(Name, ECaseSensitivity::Insensitive);
    });
}

bool MDebugDraw::IsShown(FStringView Name) const
{
    return Mode.Equals(Name, ECaseSensitivity::Insensitive) || Shown.ContainsByPredicate([Name](const FString& On)
    {
        return On.Equals(Name, ECaseSensitivity::Insensitive);
    });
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
            const FDebugCategory* const First = Categories.FindByPredicate([](const FDebugCategory& Category)
            {
                return Category.bMode;
            });
            Mode = First->Name.ToLower();
        }
        return;
    }
    const int32 Index = Shown.IndexOfByPredicate([Name](const FString& On)
    {
        return On.Equals(Name, ECaseSensitivity::Insensitive);
    });
    if (bShown && Index == IndexNone)
    {
        Shown.Add(FString(Name).ToLower());
    }
    else if (!bShown && Index != IndexNone)
    {
        Shown.RemoveAt(Index);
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
    Shown.Clear();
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
    Add(Category, {.Kind = EDebugShape::Line, .From = From, .To = To, .SecondsLeft = Seconds});
}

void MDebugDraw::Line3D(FStringView Category, FVector From, FVector To, float Seconds, float Thickness, bool bOnTop)
{
    Add(Category, {.Kind = EDebugShape::Line3D, .From = From, .To = To, .Thickness = Thickness, .bOnTop = bOnTop, .SecondsLeft = Seconds});
}

void MDebugDraw::Point3D(FStringView Category, FVector At, float Seconds, float Size, bool bOnTop)
{
    Add(Category, {.Kind = EDebugShape::Point3D, .From = At, .Thickness = Size, .bOnTop = bOnTop, .SecondsLeft = Seconds});
}

void MDebugDraw::Circle(FStringView Category, FVector Center, float Radius, float Seconds)
{
    Add(Category, {.Kind = EDebugShape::Circle, .From = Center, .Radius = Radius, .SecondsLeft = Seconds});
}

void MDebugDraw::Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation, float Seconds)
{
    Add(Category, {.Kind = EDebugShape::Box, .From = Center, .Size = Size, .Rotation = Rotation, .SecondsLeft = Seconds});
}

void MDebugDraw::Text(FStringView Category, FVector At, FStringView Words, float Seconds)
{
    Add(Category, {.Kind = EDebugShape::Text, .From = At, .Text = FString(Words), .SecondsLeft = Seconds});
}
