#include "Editor/Common/Libraries/LDebugTogglesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Objects/MEditor.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Types/FWorldDebugSettings.h"

TArray<FString> LDebugTogglesLibrary::GetGroups(const SDebugDrawSubsystem& Debug)
{
    // Modules add to each other's groups, so a group's categories may be apart
    TArray<FString> Groups;
    for (const FDebugCategory& Category : Debug.GetCategories())
    {
        Groups.AddUnique(Category.Group);
    }

    // By name, so that a menu looks the same whatever module came first
    Groups.Sort();
    return Groups;
}

void LDebugTogglesLibrary::Toggle(MEditor& Editor, FStringView Name)
{
    if (SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw())
    {
        Debug->SetShown(Name, !Debug->IsShown(Name));
        Save(Editor);
    }
}

void LDebugTogglesLibrary::SetAll(MEditor& Editor, bool bShown)
{
    if (SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw())
    {
        Debug->SetAllShown(bShown);
        Save(Editor);
    }
}

void LDebugTogglesLibrary::ShowEditorDefaults(MEditor& Editor)
{
    // The editor's own user file keeps it, so a game never shows them
    const TOptional<FSettingInfo> Show = Editor.GetApplication().GetSubsystem<MSettingRegistry>().FindSetting(FWorldDebugSettings::ShowName);
    if (!Show.IsSet() || Show.GetValue().Source != ESettingLayer::Default)
    {
        return;
    }
    Editor.GetApplication().SetUserSetting(FWorldDebugSettings::ShowName, FString(LRenderViewsLibrary::RangesCategory));
}

void LDebugTogglesLibrary::Save(MEditor& Editor)
{
    // What is chosen for a running game lasts until it stops
    if (Editor.GetPlay().IsGameDebug())
    {
        return;
    }
    Editor.GetApplication().SetUserSetting("debug.Show", Editor.GetDebugDraw()->GetShownList());
}
