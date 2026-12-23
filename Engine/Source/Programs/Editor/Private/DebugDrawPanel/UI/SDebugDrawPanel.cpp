#include "DebugDrawPanel/UI/SDebugDrawPanel.h"

#include "Common/Library/FDebugToggles.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Strings/Library/FTextSearch.h"
#include "UI/Widgets/SUI.h"

SDebugDrawPanel::SDebugDrawPanel(MEditor& InEditor)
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

void SDebugDrawPanel::Draw()
{
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        SUI::Text("This editor draws nothing over the scene.", EUITone::Faint);
        return;
    }
    const float Buttons = SUI::GetButtonWidth("Show All") + SUI::GetButtonWidth("Hide All") + SUI::GetItemSpacing().X * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - Buttons);
    (void)SUI::SearchBox("DebugDraw.Search", Search, "Search");
    SUI::SameLine();
    if (SUI::Button("Show All"))
    {
        FDebugToggles::SetAll(Editor, true);
    }
    SUI::Tooltip("Draw every kind");
    SUI::SameLine();
    if (SUI::Button("Hide All"))
    {
        FDebugToggles::SetAll(Editor, false);
    }
    SUI::Tooltip("Draw none of them");
    bool bAny = false;
    for (const FString& Group : FDebugToggles::GetGroups(*Debug))
    {
        bAny |= DrawGroup(*Debug, Group);
    }
    if (!bAny)
    {
        SUI::Text("Nothing matches.", EUITone::Faint);
    }
}

bool SDebugDrawPanel::DrawGroup(const MDebugDraw& Debug, FStringView Group)
{
    bool bAny = false;
    for (const FDebugCategory& Category : Debug.GetCategories())
    {
        // The view modes are chosen on the viewport's bar
        if (Category.bMode || Category.Group != Group || !FTextSearch::Matches(Search, {Category.Label}))
        {
            continue;
        }
        if (!bAny)
        {
            SUI::SectionLabel(Group);
            bAny = true;
        }
        const FStringView Name = Category.Name.GetText();
        bool bShown = Debug.IsShown(Name);
        SUI::AlignToFields();
        SUI::Swatch(Category.Color);
        SUI::SameLine();
        if (SUI::Checkbox(FString::Format("{}##{}", Category.Label, Name), bShown))
        {
            FDebugToggles::Toggle(Editor, Name);
        }
        SUI::Tooltip(FString::Format("show {}", Name));
    }
    return bAny;
}
