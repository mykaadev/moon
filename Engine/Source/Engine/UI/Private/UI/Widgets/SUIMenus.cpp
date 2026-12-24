#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/MUIContext.h"
#include "UI/MUIWidgetRecorder.h"
#include "UI/Widgets/FUIRecordScope.h"
#include "UI/Widgets/SUIDraw.h"

#include <imgui_internal.h>

void SUI::ClosePopup()
{
    ImGui::CloseCurrentPopup();
}

bool SUI::BeginMainMenuBar(FUISite Site)
{
    // A 30 px bar: the frame padding sets its height, and the menus in it keep the usual padding
    const float BarHeight = Scaled(30.0f);
    const float Padding = FMath::Max((BarHeight - ImGui::GetFontSize()) * 0.5f, ImGui::GetStyle().FramePadding.y);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, Padding));
    const bool bOpen = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    if (bOpen)
    {
        BeginRecordedWindow("MenuBar", "Main Menu", "Chrome, Line, FramePadding", Site);
    }
    return bOpen;
}

void SUI::EndMainMenuBar()
{
    EndRecordedContainer();
    ImGui::EndMainMenuBar();
}

// A side bar of the main viewport on the side Side, Padding inside its edges
static bool BeginViewportBar(FStringView Id, float Height, EUISurface Surface, ImGuiDir Side, ImVec2 Padding)
{
    // ImGui takes its height out of the work area
    const FUIColors& Colors = SUI::GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(FUIStyles::GetSurfaceColor(SUI::GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_MenuBarBg, FUIImGui::ToVec4(FUIStyles::GetSurfaceColor(SUI::GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.Line));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, Padding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    const FString Name = FString::Format("##{}", Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    const bool bOpen = ImGui::BeginViewportSideBar(Name.GetCStr(), ImGui::GetMainViewport(), Side, SUI::Scaled(Height), Flags);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    return bOpen;
}

bool SUI::BeginBottomBar(FStringView Id, float Height, EUISurface Surface)
{
    return BeginViewportBar(Id, Height, Surface, ImGuiDir_Down, ImVec2(Scaled(8.0f), Scaled(3.0f)));
}

bool SUI::BeginTopBar(FStringView Id, float Height, EUISurface Surface)
{
    return BeginViewportBar(Id, Height, Surface, ImGuiDir_Up, ImVec2(0.0f, 0.0f));
}

void SUI::EndTopBar()
{
    ImGui::End();
}

void SUI::EndBottomBar()
{
    ImGui::End();
}

void SUI::MenuBarBrand(FStringView Name)
{
    TextInFont(Name, EUIFont::Strong);
    SameLine(Scaled(10.0f));
}

bool SUI::BeginMenu(FStringView Label, bool bEnabled, FUISite Site)
{
    // The menu window takes the border while it begins
    const FString Text(Label);
    const bool bInMenu = ImGui::GetCurrentWindow()->DC.LayoutType == ImGuiLayoutType_Vertical;
    const float Indent = Scaled(12.0f) + Scaled(8.0f);
    if (bInMenu)
    {
        ImGui::Indent(Indent);
    }
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const bool bOpen = ImGui::BeginMenu(Text.GetCStr(), bEnabled);
    ImGui::PopStyleColor();
    if (bInMenu)
    {
        // The indent belongs to the outer menu; the submenu's own window starts without it
        ImGuiWindow* const Outer = bOpen ? ImGui::GetCurrentWindow()->ParentWindow : ImGui::GetCurrentWindow();
        if (Outer != nullptr)
        {
            Outer->DC.Indent.x -= Indent;
            Outer->DC.CursorPos.x = Outer->Pos.x + Outer->DC.Indent.x + Outer->DC.ColumnsOffset.x;
        }
    }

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

void SUI::EndMenu()
{
    EndRecordedContainer();
    ImGui::EndMenu();
}

void SUI::OpenPopupMenu(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

bool SUI::BeginPopupMenu(FStringView Id, FUISite Site)
{
    const FString Name(Id);
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const bool bOpen = ImGui::BeginPopup(Name.GetCStr());
    ImGui::PopStyleColor();
    if (bOpen)
    {
        BeginRecordedWindow("Popup", Id, "Raised, PopupLine, WindowPadding", Site);

        // A menu of a widget that is zoomed stays as easy to read as any other
        PushZoom(1.0f);
    }
    return bOpen;
}

bool SUI::IsPopupAppearing()
{
    return ImGui::IsWindowAppearing();
}

bool SUI::IsPopupOpen()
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

void SUI::EndPopupMenu()
{
    PopZoom();
    EndRecordedContainer();
    ImGui::EndPopup();
}

bool SUI::MenuItem(FStringView Label, FStringView Shortcut, bool bChecked, bool bEnabled, FStringView Badge, FUISite Site)
{
    const FUIRecordScope Record("MenuItem", Label, "Raised, Hover, Text, Accent", Site);
    return SUIDraw::MenuRow(Label, bChecked ? EUIMenuMark::Check : EUIMenuMark::None, Label, Shortcut, bEnabled, EUITone::Normal, Badge);
}

bool SUI::ToneMenuItem(FStringView Label, FStringView Shortcut, EUITone Tone, bool bEnabled)
{
    return SUIDraw::MenuRow(Label, EUIMenuMark::None, Label, Shortcut, bEnabled, Tone);
}

void SUI::PanelMenuItems()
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
        SUIDraw::MenuSection(Group.GetText());
        for (const FUIPanel& Panel : Panels.GetPanels())
        {
            if (Panel.Desc.Group != Group)
            {
                continue;
            }
            const EUIMenuMark Mark = Panel.bOpen ? EUIMenuMark::Check : EUIMenuMark::None;
            if (SUIDraw::MenuRow(Panel.Desc.Id.GetText(), Mark, Panel.Desc.Title, "", true))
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

void SUI::LayoutMenuItems()
{
    // The program's own layout as Default, then the ones people saved
    MUIContext& Context = MUIContext::GetCurrent();
    const FString Default = Context.GetDefaultLayout();
    const FString Current = Context.GetLayoutName();
    // Every preset is reached through Default, so a preset in use marks it
    const bool bOnDefault = Current.Equals(Default, ECaseSensitivity::Insensitive) || FUILayouts::IsPreset(Current);
    if (SUIDraw::MenuRow("Layout.Default", bOnDefault ? EUIMenuMark::Dot : EUIMenuMark::None,
            "Default", "", true))
    {
        Context.ApplyLayout(Default);
    }
    for (const FString& Name : Context.GetLayoutNames())
    {
        if (FUILayouts::IsPreset(Name))
        {
            continue;
        }
        if (SUIDraw::MenuRow(FString::Format("Layout.{}", Name), Name == Current ? EUIMenuMark::Dot : EUIMenuMark::None, Name, "", true))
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
