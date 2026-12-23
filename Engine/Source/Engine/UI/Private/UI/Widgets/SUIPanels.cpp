#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUIDraw.h"
#include "UI/Widgets/SUIWindowBar.h"

#include <imgui_internal.h>

bool SUI::BeginWindow(FStringView Title, bool* bOpen, FUISite Site)
{
    const float Margin = Scaled(12.0f);
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(Viewport->WorkPos.x + Margin, Viewport->WorkPos.y + Margin), ImGuiCond_FirstUseEver);
    const FString Name(Title);
    MUIContext& Context = MUIContext::GetCurrent();
    const ImGuiWindowFlags Placed = SUIWindowBar::PlaceNext(Context, ImHashStr(Name.GetCStr()));
    const ImGuiWindowFlags Fits = Placed == ImGuiWindowFlags_NoCollapse ? ImGuiWindowFlags_AlwaysAutoResize : ImGuiWindowFlags_None;
    const bool bVisible = ImGui::Begin(Name.GetCStr(), nullptr, Placed | Fits | ImGuiWindowFlags_NoSavedSettings);
    if (SUIWindowBar::Draw(Context, bOpen != nullptr))
    {
        *bOpen = false;
    }
    BeginRecordedWindow("Window", Title, "Panel, Line, WindowPadding", Site);
    ImGui::PushItemWidth(Scaled(160.0f));
    return bVisible;
}

void SUI::EndWindow()
{
    ImGui::PopItemWidth();
    EndRecordedContainer();
    ImGui::End();
}

void SUI::BeginOverlay(FStringView Id, FVector2 Position, FVector2 Size, EUIOverlay Type, bool bInteractive, FUISite Site)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(FUIImGui::ToVec2(Position));
    ImGui::SetNextWindowSize(FUIImGui::ToVec2(Size));
    ImGui::SetNextWindowViewport(Viewport->ID);
    switch (Type)
    {
    case EUIOverlay::Strip:
        ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Colors.Chrome.WithAlpha(240)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        break;
    case EUIOverlay::Corner:
        ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Colors.Chrome.WithAlpha(217)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(3.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(9.0f), Scaled(6.0f)));
        break;
    case EUIOverlay::Popup:
        ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Colors.Raised));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(4.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, Scaled(2.0f)));
        break;
    }
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.PopupLine));
    ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    if (Size.X <= 0.0f || Size.Y <= 0.0f)
    {
        Flags |= ImGuiWindowFlags_AlwaysAutoResize;
    }
    if (Type == EUIOverlay::Popup)
    {
        // It opens under a field that is being typed in, which keeps the keyboard
        Flags |= ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    }
    if (!bInteractive)
    {
        Flags |= ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing;
    }
    const FString Name(Id);
    ImGui::Begin(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);

    // The strip's accent edge, under its content
    if (Type == EUIOverlay::Strip)
    {
        const ImVec2 Min = ImGui::GetWindowPos();
        const ImVec2 Max(Min.x + ImGui::GetWindowWidth(), Min.y + ImGui::GetWindowHeight());
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(Min.x, Max.y - Scaled(2.0f)), Max, FUIImGui::ToU32(Colors.Accent));
    }
    BeginRecordedWindow("Overlay", Id, "Chrome, Raised, PopupLine, Accent", Site);
    ImGui::PushItemWidth(FUIImGui::FillWidth);
}

void SUI::EndOverlay()
{
    ImGui::PopItemWidth();
    EndRecordedContainer();
    ImGui::End();
}

void SUI::BeginFullWindow(FStringView Id, EUISurface Surface, FUISite Site)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->WorkPos);
    ImGui::SetNextWindowSize(Viewport->WorkSize);
    ImGui::SetNextWindowViewport(Viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(FUIStyles::GetSurfaceColor(GetStyle(), Surface)));
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNavFocus;
    const FString Name(Id);
    ImGui::Begin(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    BeginRecordedWindow("Window", Id, "Base, Chrome", Site);
    ImGui::PushItemWidth(FUIImGui::FillWidth);
}

void SUI::EndFullWindow()
{
    ImGui::PopItemWidth();
    EndRecordedContainer();
    ImGui::End();
}

void SUI::BeginPanel(FStringView Id, FVector2 Size, EUISurface Surface, bool bBorder, FUISite Site)
{
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, FUIImGui::ToVec4(FUIStyles::GetSurfaceColor(GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.LineSoft));
    const ImGuiChildFlags Flags = ImGuiChildFlags_AlwaysUseWindowPadding | (bBorder ? ImGuiChildFlags_Borders : ImGuiChildFlags_None);
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Panel", FUIImGui::ToVec2(Size), Flags);
    ImGui::PopStyleColor(2);
    BeginRecordedWindow("Panel", Id, "Panel, LineSoft, WindowPadding", Site);
    ImGui::PushItemWidth(FUIImGui::FillWidth);
}

void SUI::EndPanel()
{
    ImGui::PopItemWidth();
    EndRecordedContainer();
    ImGui::EndChild();
    ImGui::PopID();
}

void SUI::PanelHeader(FStringView Title, FStringView Detail)
{
    const FUIColors& Colors = GetStyle().Colors;
    const ImGuiStyle& Style = ImGui::GetStyle();
    const ImVec2 WindowPosition = ImGui::GetWindowPos();
    const float WindowWidth = ImGui::GetWindowWidth();
    const float Height = Scaled(26.0f);

    // At the top of a panel the strip covers the padding too, edge to edge
    const bool bAtTop = ImGui::GetCursorPosY() <= Style.WindowPadding.y + 0.5f;
    const float Top = bAtTop ? WindowPosition.y : ImGui::GetCursorScreenPos().y;
    const ImVec2 Min(WindowPosition.x, Top);
    const ImVec2 Max(WindowPosition.x + WindowWidth, Top + Height);
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.PanelHeader), bAtTop ? Style.ChildRounding : 0.0f, ImDrawFlags_RoundCornersTop);
    DrawList->AddLine(ImVec2(Min.x, Max.y - 1.0f), ImVec2(Max.x, Max.y - 1.0f), FUIImGui::ToU32(Colors.LineSoft));

    const SUIFontScope Scope(EUIFont::Strong);
    const float TextTop = Top + (Height - ImGui::GetTextLineHeight()) * 0.5f;
    DrawList->AddText(ImVec2(Min.x + Style.WindowPadding.x + Scaled(2.0f), TextTop), FUIImGui::ToU32(Colors.Text), FUIImGui::Begin(Title), FUIImGui::End(Title));
    if (!Detail.IsEmpty())
    {
        const SUIFontScope DetailScope(EUIFont::Text);
        const float DetailWidth = ImGui::CalcTextSize(FUIImGui::Begin(Detail), FUIImGui::End(Detail)).x;
        DrawList->AddText(ImVec2(Max.x - Style.WindowPadding.x - Scaled(2.0f) - DetailWidth, TextTop), FUIImGui::ToU32(Colors.TextFaint), FUIImGui::Begin(Detail), FUIImGui::End(Detail));
    }

    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, Max.y + Style.ItemSpacing.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

void SUI::BeginLog(FStringView Id, FVector2 Size, EUILog Type)
{
    const FUIColors& Colors = GetStyle().Colors;
    const bool bBoxed = Type == EUILog::Boxed;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, FUIImGui::ToVec4(bBoxed ? Colors.Field : FColor::Transparent()));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.LineSoft));
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Log", FUIImGui::ToVec2(Size), bBoxed ? ImGuiChildFlags_Borders : ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleColor(2);

    // The lines read how to draw from the log's window
    ImGui::GetStateStorage()->SetInt(ImGui::GetID("##LogType"), static_cast<int32>(Type));
    PushFont(EUIFont::Mono);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
}

void SUI::LogLine(FStringView Text, EUITone Tone)
{
    LogEntry("", "", Text, Tone);
}

void SUI::LogEntry(FStringView Time, FStringView Category, FStringView Message, EUITone Tone)
{
    const FUIColors& Colors = GetStyle().Colors;
    const EUILog Type = static_cast<EUILog>(ImGui::GetStateStorage()->GetInt(ImGui::GetID("##LogType"), 0));
    const float LineHeight = GetLogLineHeight();
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + FMath::Max(ImGui::GetContentRegionAvail().x, ImGui::GetWindowWidth()), Min.y + LineHeight);
    const int32 Index = static_cast<int32>(ImGui::GetCursorPosY() / LineHeight);
    if (Type == EUILog::Rows)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(Min, Max, FUIImGui::ToU32(Index % 2 == 0 ? Colors.Panel : Colors.RowAlt));
    }
    else if (Type == EUILog::Boxed && Index % 2 == 1)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(Min, Max, FUIImGui::ToU32(Colors.Panel));
    }

    const FColor NormalColor = Type == EUILog::Plain ? Colors.Text : Colors.TextCode;
    const FColor Color = Tone == EUITone::Normal ? NormalColor : FUIStyles::GetToneColor(GetStyle(), Tone);
    const float Padding = Scaled(Type == EUILog::Boxed ? 6.0f : 10.0f);
    const float Top = Min.y + (LineHeight - ImGui::GetTextLineHeight()) * 0.5f;
    float X = Min.x + Padding;
    if (!Time.IsEmpty())
    {
        ImGui::SetCursorScreenPos(ImVec2(X, Top));
        SUIDraw::ColoredText(Time, Colors.TextFaint);
        X += ImGui::CalcTextSize(FUIImGui::Begin(Time), FUIImGui::End(Time)).x + Scaled(10.0f);
    }
    if (!Category.IsEmpty())
    {
        ImGui::SetCursorScreenPos(ImVec2(X, Top));
        SUIDraw::ColoredText(Category, Tone == EUITone::Normal ? Colors.TextFaint : Color);
        X += FMath::Max(Scaled(88.0f), ImGui::CalcTextSize(FUIImGui::Begin(Category), FUIImGui::End(Category)).x) + Scaled(10.0f);
    }
    ImGui::SetCursorScreenPos(ImVec2(X, Top));
    SUIDraw::ColoredText(Message, Color);
    ImGui::SetCursorScreenPos(ImVec2(Min.x, Max.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
}

float SUI::GetLogLineHeight()
{
    const EUILog Type = static_cast<EUILog>(ImGui::GetStateStorage()->GetInt(ImGui::GetID("##LogType"), 0));
    return Type == EUILog::Rows ? FMath::Floor(Scaled(20.0f)) : FMath::Round(ImGui::GetTextLineHeight() * 1.55f);
}

void SUI::EndLog(bool bFollow)
{
    ImGui::PopStyleVar();
    PopFont();
    if (bFollow && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f)
    {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
    ImGui::PopID();
}

bool SUI::BeginTabs(FStringView Id)
{
    const FString Name(Id);
    return ImGui::BeginTabBar(Name.GetCStr(), ImGuiTabBarFlags_DrawSelectedOverline);
}

bool SUI::BeginTab(FStringView Label)
{
    const FString Name(Label);
    return ImGui::BeginTabItem(Name.GetCStr());
}

void SUI::EndTab()
{
    ImGui::EndTabItem();
}

void SUI::EndTabs()
{
    ImGui::EndTabBar();
}
