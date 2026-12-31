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

void SDebugDrawSubsystem::AddShape([[maybe_unused]] FDebugShape Shape)
{
#if !ENGINE_BUILD_SHIPPING
    Shapes.Add(MoveTemp(Shape));
#endif
}
