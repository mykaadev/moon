#include "UI/Widgets/SUIMenuSearch.h"

#include "Strings/Library/FTextSearch.h"
#include "UI/Library/FUIImGui.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

#include <imgui.h>

SUIMenuSearch::SUIMenuSearch(FStringView Hint, float Width)
    : Search(MUIContext::GetCurrent().MenuSearch)
{
    // Each menu opens with an empty search, ready to type in
    if (SUI::IsPopupAppearing())
    {
        Search = FUIMenuSearch();
        SUI::FocusNext();
    }

    // The keys are read before the field, which keeps the keyboard and would take the first Esc for itself
    if (SUI::IsShortcutPressed("Escape", true))
    {
        SUI::ClosePopup();
    }
    bEnter = SUI::IsShortcutPressed("Enter", true);
    const int32 Step = (SUI::IsShortcutPressed("Down", true) ? 1 : 0) - (SUI::IsShortcutPressed("Up", true) ? 1 : 0);
    if (Step != 0 && Search.Shown > 0)
    {
        Search.Chosen = FMath::Clamp(Search.Chosen + Step, 0, Search.Shown - 1);
        bMoved = true;
    }
    SUI::SetNextWidth(Width);
    if (SUI::SearchBox("Menu.Search", Search.Text, Hint))
    {
        Search.Chosen = Search.Text.IsEmpty() ? IndexNone : 0;
        bMoved = true;
    }

    SUI::Space(2.0f);

    // A long list scrolls below the search
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, SUI::Scaled(380.0f)));
    ImGui::BeginChild("##Rows", ImVec2(Width, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize);
}

SUIMenuSearch::~SUIMenuSearch()
{
    if (Shown == 0)
    {
        SUI::TextInFont("No match.", EUIFont::Small, EUITone::Faint);
    }
    Search.Shown = Shown;
    ImGui::EndChild();
}

const FString& SUIMenuSearch::GetText() const
{
    return Search.Text;
}

bool SUIMenuSearch::Shows(FStringView Text) const
{
    // The part of a label after ## is its id, which no one sees
    const int32 IdStart = Text.Find("##");
    return FTextSearch::Matches(Search.Text, {IdStart == IndexNone ? Text : Text.Left(IdStart)});
}

bool SUIMenuSearch::WasPicked()
{
    const bool bChosen = Shown == Search.Chosen;
    ++Shown;
    if (!bChosen)
    {
        return false;
    }
    if (bMoved)
    {
        SUI::KeepLastVisible();
    }
    const ImU32 Color = FUIImGui::ToU32(SUI::GetStyle().Colors.Accent.WithAlpha(60));
    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), Color, SUI::Scaled(3.0f));
    return bEnter;
}
