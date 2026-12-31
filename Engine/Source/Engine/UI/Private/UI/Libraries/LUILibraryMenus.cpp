#include "UI/Libraries/LUILibrary.h"

#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIGlyphsLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Types/FUIRecordScope.h"

#include <imgui_internal.h>

/** The sides of the icon and of the arrow of a menu button, and the room beside them, in pixels at the normal size */
static constexpr float MenuButtonIcon = 15.0f;
static constexpr float MenuButtonArrow = 11.0f;
static constexpr float MenuButtonGap = 5.0f;

/** The least width of a menu with folds, and how far their rows are to the right, in pixels at the normal size */
static constexpr float MenuFoldWidth = 184.0f;
static constexpr float MenuFoldIndent = 14.0f;

// The room inside the edges of a menu, in pixels
static ImVec2 GetMenuPadding()
{
    const FVector2 Padding = LUILibrary::GetStyle().Metrics.MenuPadding;
    return ImVec2(LUILibrary::Scaled(Padding.X), LUILibrary::Scaled(Padding.Y));
}

void LUILibrary::ClosePopup()
{
    ImGui::CloseCurrentPopup();
}

bool LUILibrary::BeginMainMenuBar(FUISite Site)
{
    // A 30 px bar: the frame padding sets its height, and the menus in it keep the usual padding
    const float BarHeight = Scaled(30.0f);
    const float Padding = LMathLibrary::Max((BarHeight - ImGui::GetFontSize()) * 0.5f, ImGui::GetStyle().FramePadding.y);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, Padding));
    const bool bOpen = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    if (bOpen)
    {
        BeginRecordedWindow("MenuBar", "Main Menu", "Chrome, Line, FramePadding", Site);
    }
    return bOpen;
}

void LUILibrary::EndMainMenuBar()
{
    EndRecordedContainer();
    ImGui::EndMainMenuBar();
}

// A side bar of the main viewport on the side Side, Padding inside its edges
static bool BeginViewportBar(FStringView Id, float Height, EUISurface Surface, ImGuiDir Side, ImVec2 Padding)
{
    // ImGui takes its height out of the work area
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, LUIImGuiLibrary::ToVec4(LUIStylesLibrary::GetSurfaceColor(LUILibrary::GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_MenuBarBg, LUIImGuiLibrary::ToVec4(LUIStylesLibrary::GetSurfaceColor(LUILibrary::GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(Colors.Line));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, Padding);
    // One at the bottom has a line above it, and one at the top is part of the bar over it
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, Side == ImGuiDir_Down ? 1.0f : 0.0f);
    const FString Name = FString::Format("##{}", Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    const bool bOpen = ImGui::BeginViewportSideBar(Name.GetCStr(), ImGui::GetMainViewport(), Side, LUILibrary::Scaled(Height), Flags);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    return bOpen;
}

bool LUILibrary::BeginBottomBar(FStringView Id, float Height, EUISurface Surface)
{
    return BeginViewportBar(Id, Height, Surface, ImGuiDir_Down, ImVec2(Scaled(8.0f), Scaled(3.0f)));
}

bool LUILibrary::BeginTopBar(FStringView Id, float Height, EUISurface Surface)
{
    return BeginViewportBar(Id, Height, Surface, ImGuiDir_Up, ImVec2(0.0f, 0.0f));
}

void LUILibrary::EndTopBar()
{
    ImGui::End();
}

void LUILibrary::EndBottomBar()
{
    ImGui::End();
}

void LUILibrary::MenuBarBrand(FStringView Name)
{
    TextInFont(Name, EUIFont::Strong);
    SameLine(10.0f);
}

bool LUILibrary::BeginMenu(FStringView Label, bool bEnabled, FUISite Site)
{
    // The menu window takes the border and the padding while it begins
    const FString Text(Label);
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(GetStyle().Colors.PopupLine));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, GetMenuPadding());
    const bool bInMenu = ImGui::GetCurrentWindow()->DC.LayoutType == ImGuiLayoutType_Vertical;
    const bool bOpen = bInMenu ? LUIDrawLibrary::BeginSubmenu(Label, bEnabled) : ImGui::BeginMenu(Text.GetCStr(), bEnabled);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    // The menu's title is the last item, in the window that holds it
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        Recorder->AddLastWidget("Menu", Label, "Hover, Text", Site);
    }
    if (bOpen)
    {
        BeginRecordedWindow("Popup", Label, "Raised, PopupLine, WindowPadding", Site);
    }
    return bOpen;
}

void LUILibrary::EndMenu()
{
    EndRecordedContainer();
    ImGui::EndMenu();
}

void LUILibrary::OpenPopupMenu(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

bool LUILibrary::BeginPopupMenu(FStringView Id, FUISite Site)
{
    const FString Name(Id);
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(GetStyle().Colors.PopupLine));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, GetMenuPadding());
    const bool bOpen = ImGui::BeginPopup(Name.GetCStr());
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (bOpen)
    {
        BeginRecordedWindow("Popup", Id, "Raised, PopupLine, WindowPadding", Site);

        // A menu of a widget that is zoomed stays as easy to read as any other
        PushZoom(1.0f);
    }
    return bOpen;
}

bool LUILibrary::BeginMenuButton(FStringView Id, FStringView Label, FUIIcon Icon, FStringView Tooltip, bool bOn, FUISite Site)
{
    const FUIColors& Colors = GetStyle().Colors;
    const FString Name(Id);
    const ImVec2 Size(GetMenuButtonWidth(Label, Icon), ImGui::GetFrameHeight());
    ImVec2 Min;
    ImVec2 Max;
    {
        const FUIRecordScope Record("MenuButton", Id, "Accent, Hover, TextCode, TextFaint, Rounding", Site);
        if (ImGui::InvisibleButton(Name.GetCStr(), Size))
        {
            ImGui::OpenPopup(Name.GetCStr());
        }
        Min = ImGui::GetItemRectMin();
        Max = ImGui::GetItemRectMax();
    }
    const bool bOpen = ImGui::IsPopupOpen(Name.GetCStr());
    const bool bHovered = ImGui::IsItemHovered();
    ImDrawList& DrawList = *ImGui::GetWindowDrawList();
    if (bOn || bOpen || bHovered)
    {
        const FColor Fill = bOn ? Colors.Accent.WithAlpha(bOpen || bHovered ? 72 : 48) : Colors.Hover;
        DrawList.AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Fill), ImGui::GetStyle().FrameRounding);
    }
    const FColor TextColor = bOn ? Colors.ChipAccentText : (bOpen || bHovered ? Colors.Text : Colors.TextCode);
    const ImU32 Ink = ImGui::GetColorU32(LUIImGuiLibrary::ToVec4(TextColor));
    const float Middle = (Min.y + Max.y) * 0.5f;
    float Left = Min.x + ImGui::GetStyle().FramePadding.x;
    if (Icon != EUIIcon::None)
    {
        LUIGlyphsLibrary::DrawIcon(DrawList, ImVec2(Left + Scaled(MenuButtonIcon) * 0.5f, Middle), Icon, Scaled(MenuButtonIcon), Ink);
        Left += Scaled(MenuButtonIcon + MenuButtonGap);
    }
    DrawList.AddText(ImVec2(Left, LMathLibrary::Round(Middle - ImGui::GetTextLineHeight() * 0.5f)), Ink, LUIImGuiLibrary::Begin(Label), LUIImGuiLibrary::End(Label));
    LUIGlyphsLibrary::DrawIcon(DrawList, ImVec2(Max.x - ImGui::GetStyle().FramePadding.x - Scaled(MenuButtonArrow) * 0.5f, Middle), EUIIcon::ChevronDown,
        Scaled(MenuButtonArrow), ImGui::GetColorU32(LUIImGuiLibrary::ToVec4(bOn ? Colors.ChipAccentText : Colors.TextFaint)));
    if (!bOpen)
    {
        LUILibrary::Tooltip(Tooltip);
        return false;
    }

    // Under the button, from its left edge, or from its right one when it stands at the end of the window
    const ImGuiViewport& Viewport = *ImGui::GetWindowViewport();
    const bool bAtEnd = Min.x > Viewport.WorkPos.x + Viewport.WorkSize.x * 0.6f;
    ImGui::SetNextWindowPos(ImVec2(bAtEnd ? Max.x : Min.x, Max.y + Scaled(3.0f)), ImGuiCond_Always, ImVec2(bAtEnd ? 1.0f : 0.0f, 0.0f));
    return BeginPopupMenu(Id, Site);
}

float LUILibrary::GetMenuButtonWidth(FStringView Label, FUIIcon Icon)
{
    const float Text = Label.IsEmpty() ? 0.0f : MeasureText(Label) + Scaled(MenuButtonGap);
    const float Picture = Icon == EUIIcon::None ? 0.0f : Scaled(MenuButtonIcon + MenuButtonGap);
    return ImGui::GetStyle().FramePadding.x * 2.0f + Picture + Text + Scaled(MenuButtonArrow);
}

bool LUILibrary::IsPopupAppearing()
{
    return ImGui::IsWindowAppearing();
}

bool LUILibrary::IsPopupOpen()
{
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    for (const ImGuiPopupData& Popup : ImGui::GetCurrentContext()->OpenPopupStack)
    {
        if (Popup.Window != nullptr && Popup.Window->ParentWindow == Window)
        {
            return true;
        }
    }
    return false;
}

void LUILibrary::EndPopupMenu()
{
    PopZoom();
    EndRecordedContainer();
    ImGui::EndPopup();
}

bool LUILibrary::MenuItem(FStringView Label, FStringView Shortcut, bool bChecked, bool bEnabled, FStringView Badge, FUIIcon Icon, FUISite Site)
{
    const FUIRecordScope Record("MenuItem", Label, "Raised, Hover, Text, Accent", Site);
    FUIMenuRow Row;
    Row.Id = Label;
    Row.Title = Label;
    Row.Note = Shortcut;
    Row.Badge = Badge;
    Row.Icon = Icon;
    Row.Mark = bChecked ? EUIMenuMark::Check : EUIMenuMark::None;
    Row.bEnabled = bEnabled;
    return LUIDrawLibrary::MenuRow(Row);
}

bool LUILibrary::ToneMenuItem(FStringView Label, FStringView Shortcut, EUITone Tone, bool bEnabled)
{
    FUIMenuRow Row;
    Row.Id = Label;
    Row.Title = Label;
    Row.Tone = Tone;
    Row.Note = Shortcut;
    Row.bEnabled = bEnabled;
    return LUIDrawLibrary::MenuRow(Row);
}

bool LUILibrary::MenuChoice(FStringView Label, bool bChosen, bool bEnabled, FUISite Site)
{
    const FUIRecordScope Record("MenuChoice", Label, "Raised, Hover, Text, Accent", Site);
    FUIMenuRow Row;
    Row.Id = Label;
    Row.Title = Label;
    Row.Mark = bChosen ? EUIMenuMark::ChoiceOn : EUIMenuMark::ChoiceOff;
    Row.bEnabled = bEnabled;
    Row.bKeepsOpen = true;
    return LUIDrawLibrary::MenuRow(Row);
}

bool LUILibrary::MenuSwitch(FStringView Label, bool bOn, bool bEnabled, FUISite Site)
{
    const FUIRecordScope Record("MenuSwitch", Label, "Raised, Hover, Text, Accent", Site);
    FUIMenuRow Row;
    Row.Id = Label;
    Row.Title = Label;
    Row.Mark = bOn ? EUIMenuMark::SwitchOn : EUIMenuMark::SwitchOff;
    Row.bEnabled = bEnabled;
    Row.bKeepsOpen = true;
    return LUIDrawLibrary::MenuRow(Row);
}

void LUILibrary::MenuSection(FStringView Text)
{
    ImGui::Dummy(ImVec2(0.0f, Scaled(1.0f)));
    SectionLabel(Text);
}

bool LUILibrary::BeginMenuFold(FStringView Label, FStringView State, FUISite Site)
{
    // As wide as most rows in it need, so that the menu keeps its width when it opens
    const FString Name(Label);
    bool& bOpen = *ImGui::GetStateStorage()->GetBoolRef(ImGui::GetID(Name.GetCStr()));
    {
        const FUIRecordScope Record("MenuFold", Label, "Raised, Hover, Text, Accent", Site);
        FUIMenuRow Row;
        Row.Id = Label;
        Row.Title = Label;
        Row.Note = State;
        Row.Mark = bOpen ? EUIMenuMark::FoldOpen : EUIMenuMark::FoldClosed;
        Row.bKeepsOpen = true;
        if (LUIDrawLibrary::MenuRow(Row))
        {
            bOpen = !bOpen;
        }
    }
    ImGuiWindow& Window = *ImGui::GetCurrentWindow();
    Window.DC.CursorMaxPos.x = LMathLibrary::Max(Window.DC.CursorMaxPos.x, Window.DC.CursorStartPos.x + Scaled(MenuFoldWidth));
    if (bOpen)
    {
        ImGui::Indent(Scaled(MenuFoldIndent));
    }
    return bOpen;
}

void LUILibrary::EndMenuFold()
{
    ImGui::Unindent(Scaled(MenuFoldIndent));
}

// A row of a menu that shows a mark before its title; true when chosen
static bool DrawMarkedRow(FStringView Id, FStringView Title, EUIMenuMark Mark)
{
    FUIMenuRow Row;
    Row.Id = Id;
    Row.Title = Title;
    Row.Mark = Mark;
    return LUIDrawLibrary::MenuRow(Row);
}

void LUILibrary::PanelMenuItems()
{
    MUIContext& Context = MUIContext::GetCurrent();
    MUIPanelRegistry& Panels = Context.GetPanels();

    // Groups in the order their first panel registered
    TArray<FName> Groups;
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        Groups.AddUnique(Panel.Desc.Group);
    }
    if (Groups.IsEmpty())
    {
        Text("No panels.", EUITone::Faint);
        return;
    }

    for (const FName Group : Groups)
    {
        MenuSection(Group.GetText());
        for (const FUIPanel& Panel : Panels.GetPanels())
        {
            if (Panel.Desc.Group != Group)
            {
                continue;
            }
            const EUIMenuMark Mark = Panel.bOpen ? EUIMenuMark::Check : EUIMenuMark::None;
            if (DrawMarkedRow(Panel.Desc.Id.GetText(), Panel.Desc.Title, Mark))
            {
                if (Panel.bOpen && Context.IsPanelInFront(Panel.Desc.Id) && Panel.Desc.bCanClose)
                {
                    Panels.SetOpen(Panel.Desc.Id, false);
                }
                else
                {
                    Context.FocusPanel(Panel.Desc.Id);
                }
            }
        }
    }
}

void LUILibrary::LayoutMenuItems()
{
    // The program's own layout as Default, then the ones people saved
    MUIContext& Context = MUIContext::GetCurrent();
    const FString Default = Context.GetDefaultLayout();
    const FString Current = Context.GetLayoutName();
    // Every preset is reached through Default, so a preset in use marks it
    const bool bOnDefault = Current.Equals(Default, ECaseSensitivity::Insensitive) || LUILayoutsLibrary::IsPreset(Current);
    if (DrawMarkedRow("Layout.Default", "Default", bOnDefault ? EUIMenuMark::Dot : EUIMenuMark::None))
    {
        Context.ApplyLayout(Default);
    }
    for (const FString& Name : Context.GetLayoutNames())
    {
        if (LUILayoutsLibrary::IsPreset(Name))
        {
            continue;
        }
        if (DrawMarkedRow(FString::Format("Layout.{}", Name), Name, Name == Current ? EUIMenuMark::Dot : EUIMenuMark::None))
        {
            Context.ApplyLayout(Name);
        }
    }
    Separator();
    if (MenuItem("Save Layout As\xE2\x80\xA6"))
    {
        Context.OpenSaveLayoutDialog();
    }
    if (MenuItem("Reset to Default"))
    {
        Context.ResetLayout();
        Context.Notify(EUINotify::Info, "Layout reset to Default.");
    }
}
