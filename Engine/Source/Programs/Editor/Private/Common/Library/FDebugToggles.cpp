#include "Common/Library/FDebugToggles.h"

#include "Application/MApplication.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"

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

void FDebugToggles::Save(MEditor& Editor)
{
    Editor.GetApplication().SetUserSetting("debug.Show", Editor.GetDebugDraw()->GetShownList());
}
