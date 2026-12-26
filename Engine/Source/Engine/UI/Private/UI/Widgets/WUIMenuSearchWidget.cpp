#include "UI/Widgets/WUIMenuSearchWidget.h"

#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

#include <imgui.h>

WUIMenuSearchWidget::WUIMenuSearchWidget(FStringView Hint, float Width)
    : Search(MUIContext::GetCurrent().MenuSearch)
{
    // Each menu opens with an empty search, ready to type in
    if (LUILibrary::IsPopupAppearing())
    {
        Search = FUIMenuSearch();
        LUILibrary::FocusNext();
    }

    // The keys are read before the field, which keeps the keyboard and would take the first Esc for itself
    if (LUILibrary::IsShortcutPressed("Escape", true))
    {
        LUILibrary::ClosePopup();
    }
    bEnter = LUILibrary::IsShortcutPressed("Enter", true);
    const int32 Step = (LUILibrary::IsShortcutPressed("Down", true) ? 1 : 0) - (LUILibrary::IsShortcutPressed("Up", true) ? 1 : 0);
    if (Step != 0 && Search.Shown > 0)
    {
        Search.Chosen = LMathLibrary::Clamp(Search.Chosen + Step, 0, Search.Shown - 1);
        bMoved = true;
    }
    LUILibrary::SetNextWidth(Width);
    if (LUILibrary::SearchBox("Menu.Search", Search.Text, Hint))
    {
        Search.Chosen = Search.Text.IsEmpty() ? IndexNone : 0;
        bMoved = true;
    }

    LUILibrary::Space(2.0f);

    // A long list scrolls below the search
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, LUILibrary::Scaled(380.0f)));
    ImGui::BeginChild("##Rows", ImVec2(Width, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize);
}

WUIMenuSearchWidget::~WUIMenuSearchWidget()
{
    if (Shown == 0)
    {
        LUILibrary::TextInFont("No match.", EUIFont::Small, EUITone::Faint);
    }
    Search.Shown = Shown;
    ImGui::EndChild();
}

const FString& WUIMenuSearchWidget::GetText() const
{
    return Search.Text;
}

bool WUIMenuSearchWidget::Shows(FStringView Text) const
{
    // The part of a label after ## is its id, which no one sees
    const int32 IdStart = Text.Find("##");
    return LTextSearchLibrary::Matches(Search.Text, {IdStart == IndexNone ? Text : Text.Left(IdStart)});
}

bool WUIMenuSearchWidget::WasPicked()
{
    const bool bChosen = Shown == Search.Chosen;
    ++Shown;
    if (!bChosen)
    {
        return false;
    }
    if (bMoved)
    {
        LUILibrary::KeepLastVisible();
    }
    const ImU32 Color = LUIImGuiLibrary::ToU32(LUILibrary::GetStyle().Colors.Accent.WithAlpha(60));
    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), Color, LUILibrary::Scaled(3.0f));
    return bEnter;
}
