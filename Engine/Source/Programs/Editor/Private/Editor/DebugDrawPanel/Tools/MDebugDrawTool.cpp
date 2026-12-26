#include "Editor/DebugDrawPanel/Tools/MDebugDrawTool.h"

#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LDebugTogglesLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

MDebugDrawTool::MDebugDrawTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::DebugDraw, "Debug Draw");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::Eye;
    Panel.DefaultDock = EUIDock::Right;
    Panel.DefaultSize = FVector2(300.0f, 460.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void MDebugDrawTool::Draw()
{
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        LUILibrary::Text("This editor draws nothing over the scene.", EUITone::Faint);
        return;
    }
    const float Buttons = LUILibrary::GetButtonWidth("Show All") + LUILibrary::GetButtonWidth("Hide All") + LUILibrary::GetItemSpacing().X * 2.0f;
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - Buttons);
    (void)LUILibrary::SearchBox("DebugDraw.Search", Search, "Search");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Show All"))
    {
        LDebugTogglesLibrary::SetAll(Editor, true);
    }
    LUILibrary::Tooltip("Draw every kind");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Hide All"))
    {
        LDebugTogglesLibrary::SetAll(Editor, false);
    }
    LUILibrary::Tooltip("Draw none of them");
    bool bAny = false;
    for (const FString& Group : LDebugTogglesLibrary::GetGroups(*Debug))
    {
        bAny |= DrawGroup(*Debug, Group);
    }
    if (!bAny)
    {
        LUILibrary::Text("Nothing matches.", EUITone::Faint);
    }
}

bool MDebugDrawTool::DrawGroup(const SDebugDrawSubsystem& Debug, FStringView Group)
{
    bool bAny = false;
    for (const FDebugCategory& Category : Debug.GetCategories())
    {
        // The view modes are chosen on the viewport's bar
        if (Category.bMode || Category.Group != Group || !LTextSearchLibrary::Matches(Search, {Category.Label}))
        {
            continue;
        }
        if (!bAny)
        {
            LUILibrary::SectionLabel(Group);
            bAny = true;
        }
        const FStringView Name = Category.Name.GetText();
        bool bShown = Debug.IsShown(Name);
        LUILibrary::AlignToFields();
        LUILibrary::Swatch(Category.Color);
        LUILibrary::SameLine();
        if (LUILibrary::Checkbox(FString::Format("{}##{}", Category.Label, Name), bShown))
        {
            LDebugTogglesLibrary::Toggle(Editor, Name);
        }
        LUILibrary::Tooltip(FString::Format("show {}", Name));
    }
    return bAny;
}
