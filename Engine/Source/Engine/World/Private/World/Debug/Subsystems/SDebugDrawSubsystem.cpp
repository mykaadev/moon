#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FWorldDebugSettings.h"

void SDebugDrawSubsystem::OnFixedUpdate(MWorld&, float FixedDeltaTime)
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

void SDebugDrawSubsystem::AddCategory(const FDebugCategory& Category)
{
    if (FindCategory(Category.Name.GetText()) != nullptr)
    {
        return;
    }
    Categories.Add(Category);
    if (Category.bMode && Mode.IsEmpty())
    {
        Mode = FString(Category.Name.GetText()).ToLower();
    }
}

void SDebugDrawSubsystem::Initialize([[maybe_unused]] MSession& Session)
{
    // Shipping builds keep it empty: no categories, so nothing is ever drawn
#if !ENGINE_BUILD_SHIPPING
    if (const MDebugCategoryRegistry* const Registered = Session.FindSubsystem<MDebugCategoryRegistry>())
    {
        AddCategories(*Registered);
    }
    Settings = Session.FindSubsystem<MSettingRegistry>();
    ApplySettings();
#endif
}

void SDebugDrawSubsystem::OnSettingsChanged(const FStructInfo& Struct)
{
    if (&Struct == &LReflectionLibrary::GetStruct<FWorldDebugSettings>())
    {
        ApplySettings();
    }
}

void SDebugDrawSubsystem::ApplySettings()
{
    if (Settings != nullptr)
    {
        SetShownList(Settings->GetSettings<FWorldDebugSettings>().Show);
    }
}

void SDebugDrawSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Group = ETickGroup::PrePhysics;
    Types.RegisterSubsystem<SDebugDrawSubsystem>(MoveTemp(Type));
}

void SDebugDrawSubsystem::AddCategories(const MDebugCategoryRegistry& Registered)
{
    // The modes first, so menus list them above the drawing
    for (const bool bModes : {true, false})
    {
        for (const FDebugCategory& Category : Registered.GetAll())
        {
            if (Category.bMode == bModes)
            {
                AddCategory(Category);
            }
        }
    }
}

const FDebugCategory* SDebugDrawSubsystem::FindCategory(FStringView Name) const
{
    return Categories.FindByPredicate([Name](const FDebugCategory& Category)
    {
        return Category.Name == FName::FromRuntime(Name);
    });
}

bool SDebugDrawSubsystem::IsShown(FStringView Name) const
{
    return Mode.Equals(Name, ECaseSensitivity::Insensitive) || Shown.ContainsByPredicate([Name](const FString& On)
    {
        return On.Equals(Name, ECaseSensitivity::Insensitive);
    });
}

void SDebugDrawSubsystem::SetShown(FStringView Name, bool bShown)
{
    const FDebugCategory* const Found = FindCategory(Name);
    if (Found != nullptr && Found->bMode)
    {
        if (bShown)
        {
            Mode = FString(Found->Name.GetText()).ToLower();
        }
        else if (Mode.Equals(Name, ECaseSensitivity::Insensitive))
        {
            // Back to the first mode, the view as it normally looks
            const FDebugCategory* const First = Categories.FindByPredicate([](const FDebugCategory& Category)
            {
                return Category.bMode;
            });
            Mode = FString(First->Name.GetText()).ToLower();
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

void SDebugDrawSubsystem::SetAllShown(bool bShown)
{
    for (const FDebugCategory& Category : Categories)
    {
        if (!Category.bMode)
        {
            SetShown(Category.Name.GetText(), bShown);
        }
    }
}

FString SDebugDrawSubsystem::GetShownList() const
{
    TArray<FString> Names = Shown;
    Names.Sort();
    return FString::Join(Names, ",");
}

void SDebugDrawSubsystem::SetShownList(FStringView List)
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

void SDebugDrawSubsystem::AddShape(FStringView Category, FDebugShape Shape)
{
    if (ENGINE_BUILD_SHIPPING || !IsShown(Category))
    {
        return;
    }
    const FDebugCategory* const Found = FindCategory(Category);
    Shape.Color = Found != nullptr ? Found->Color : FColor::White();
    Shapes.Add(MoveTemp(Shape));
}

void SDebugDrawSubsystem::Line(FStringView Category, FVector From, FVector To, float Seconds)
{
    FDebugShape Shape;
    Shape.Type = EDebugShape::Line;
    Shape.From = From;
    Shape.To = To;
    Shape.SecondsLeft = Seconds;
    AddShape(Category, MoveTemp(Shape));
}

void SDebugDrawSubsystem::Line3D(FStringView Category, FVector From, FVector To, float Seconds, float Thickness, bool bOnTop)
{
    FDebugShape Shape;
    Shape.Type = EDebugShape::Line3D;
    Shape.From = From;
    Shape.To = To;
    Shape.Thickness = Thickness;
    Shape.bOnTop = bOnTop;
    Shape.SecondsLeft = Seconds;
    AddShape(Category, MoveTemp(Shape));
}

void SDebugDrawSubsystem::Point3D(FStringView Category, FVector At, float Seconds, float Size, bool bOnTop)
{
    FDebugShape Shape;
    Shape.Type = EDebugShape::Point3D;
    Shape.From = At;
    Shape.Thickness = Size;
    Shape.bOnTop = bOnTop;
    Shape.SecondsLeft = Seconds;
    AddShape(Category, MoveTemp(Shape));
}

void SDebugDrawSubsystem::Circle(FStringView Category, FVector Center, float Radius, float Seconds)
{
    FDebugShape Shape;
    Shape.Type = EDebugShape::Circle;
    Shape.From = Center;
    Shape.Radius = Radius;
    Shape.SecondsLeft = Seconds;
    AddShape(Category, MoveTemp(Shape));
}

void SDebugDrawSubsystem::Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation, float Seconds)
{
    FDebugShape Shape;
    Shape.Type = EDebugShape::Box;
    Shape.From = Center;
    Shape.Size = Size;
    Shape.Rotation = Rotation;
    Shape.SecondsLeft = Seconds;
    AddShape(Category, MoveTemp(Shape));
}

void SDebugDrawSubsystem::Text(FStringView Category, FVector At, FStringView Words, float Seconds)
{
    FDebugShape Shape;
    Shape.Type = EDebugShape::Text;
    Shape.From = At;
    Shape.Text = FString(Words);
    Shape.SecondsLeft = Seconds;
    AddShape(Category, MoveTemp(Shape));
}
