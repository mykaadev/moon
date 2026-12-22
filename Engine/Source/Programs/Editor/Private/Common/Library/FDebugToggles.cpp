#include "Common/Library/FDebugToggles.h"

#include "Application/MApplication.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Rendering/Library/FRenderViews.h"
#include "Settings/MSettings.h"
#include "World/Data/FWorldDebugSettings.h"

TArray<FString> FDebugToggles::GetGroups(const MDebugDraw& Debug)
{
    // Modules add to each other's groups, so a group's categories may be apart
    TArray<FString> Groups;
    for (const FDebugCategory& Category : Debug.GetCategories())
    {
        Groups.AddUnique(Category.Group);
    }
    return Groups;
}

void FDebugToggles::Toggle(MEditor& Editor, FStringView Name)
{
    if (MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        Debug->SetShown(Name, !Debug->IsShown(Name));
        Save(Editor);
    }
}

void FDebugToggles::SetAll(MEditor& Editor, bool bShown)
{
    if (MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        Debug->SetAllShown(bShown);
        Save(Editor);
    }
}

void FDebugToggles::ShowEditorDefaults(MEditor& Editor)
{
    // The editor's own user file keeps it, so a game never shows them
    const TOptional<FSettingInfo> Show = Editor.GetApplication().GetSubsystem<MSettings>().FindSetting(FWorldDebugSettings::ShowName);
    if (!Show.IsSet() || Show.GetValue().Source != ESettingLayer::Default)
    {
        return;
    }
    Editor.GetApplication().SetUserSetting(FWorldDebugSettings::ShowName, FString(FRenderViews::RangesCategory));
}

void FDebugToggles::Save(MEditor& Editor)
{
    // What is chosen for a running game lasts until it stops
    if (Editor.IsGameDebug())
    {
        return;
    }
    Editor.GetApplication().SetUserSetting("debug.Show", Editor.GetDebugDraw()->GetShownList());
}
