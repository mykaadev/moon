#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUIDraw.h"

#include <imgui_internal.h>

void SUI::ClosePopup()
{
    ImGui::CloseCurrentPopup();
}

bool SUI::BeginMainMenuBar()
{
    // A 30 px bar: the frame padding sets its height, and the menus in it keep the usual padding
    const float BarHeight = Scaled(30.0f);
    const float Padding = FMath::Max((BarHeight - ImGui::GetFontSize()) * 0.5f, ImGui::GetStyle().FramePadding.y);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, Padding));
    const bool bOpen = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    return bOpen;
}

void SUI::EndMainMenuBar()
{
    ImGui::EndMainMenuBar();
}

bool SUI::BeginBottomBar(FStringView Id, float Height, EUISurface Surface)
{
    // A side bar of the main viewport: ImGui takes its height out of the work area that the dock space fills
    const FUIColors& Colors = GetStyle().Colors;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(FUIStyles::GetSurfaceColor(GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_MenuBarBg, FUIImGui::ToVec4(FUIStyles::GetSurfaceColor(GetStyle(), Surface)));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Colors.Line));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(8.0f), Scaled(3.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    const FString Name = FString::Format("##{}", Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    const bool bOpen = ImGui::BeginViewportSideBar(Name.GetCStr(), ImGui::GetMainViewport(), ImGuiDir_Down, Scaled(Height), Flags);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    return bOpen;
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

bool SUI::BeginMenu(FStringView Label, bool bEnabled)
{
    // The menu's window takes the border while it begins
    // Inside a menu, the label lines up with the items' titles, after their mark column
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
    return bOpen;
}

void SUI::EndMenu()
{
    ImGui::EndMenu();
}

void SUI::OpenPopupMenu(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

bool SUI::BeginPopupMenu(FStringView Id)
{
    const FString Name(Id);
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const bool bOpen = ImGui::BeginPopup(Name.GetCStr());
    ImGui::PopStyleColor();
    return bOpen;
}

void SUI::EndPopupMenu()
{
    ImGui::EndPopup();
}

bool SUI::MenuItem(FStringView Label, FStringView Shortcut, bool bChecked, bool bEnabled, FStringView Badge)
{
    return SUIDraw::MenuRow(Label, bChecked ? EUIMenuMark::Check : EUIMenuMark::None, Label, Shortcut, bEnabled, EUITone::Normal, Badge);
}

bool SUI::ToneMenuItem(FStringView Label, FStringView Shortcut, EUITone Tone, bool bEnabled)
{
    return SUIDraw::MenuRow(Label, EUIMenuMark::None, Label, Shortcut, bEnabled, Tone);
}

void SUI::PanelMenuItems()
{
    MUIContext& Context = MUIContext::Get();
    MUIPanelRegistry& Panels = Context.GetPanels();

    // Groups in the order their first panel registered
    TArray<FString> Groups;
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        Groups.AddUnique(Panel.Desc.Group);
    }
    if (Groups.IsEmpty())
    {
        Text("No panels.", EUITone::Faint);
        return;
    }

    for (const FString& Group : Groups)
    {
        SUIDraw::MenuSection(Group);
        for (const FUIPanel& Panel : Panels.GetPanels())
        {
            if (Panel.Desc.Group != Group)
            {
                continue;
            }
            const EUIMenuMark Mark = Panel.bOpen ? EUIMenuMark::Check : EUIMenuMark::None;
            if (SUIDraw::MenuRow(Panel.Desc.Id, Mark, Panel.Desc.Title, "", true))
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
    MUIContext& Context = MUIContext::Get();
    Separator();
    SUIDraw::MenuSection("Layouts");
    for (const FString& Name : Context.GetLayoutNames())
    {
        const EUIMenuMark Mark = Name == Context.GetLayoutName() ? EUIMenuMark::Dot : EUIMenuMark::None;
        if (SUIDraw::MenuRow(FString::Format("Layout.{}", Name), Mark, Name, FUILayouts::IsPreset(Name) ? "engine" : "yours", true))
        {
            Context.ApplyLayout(Name);
        }
    }
    if (MenuItem("Save Layout as…"))
    {
        Context.OpenSaveLayoutDialog();
    }
    if (MenuItem(FString::Format("Reset to {}", Context.GetDefaultLayout())))
    {
        Context.ResetLayout();
        Context.Notify(EUINotify::Info, FString::Format("Layout reset to {}.", Context.GetDefaultLayout()));
    }
}

float SUI::GetLayoutStatusWidth()
{
    const MUIContext& Context = MUIContext::Get();
    float Width = MeasureText("Layout:", EUIFont::Small) + Scaled(4.0f) + MeasureText(Context.GetLayoutName(), EUIFont::Small) + ImGui::GetStyle().ItemSpacing.x;
    if (Context.IsLayoutModified())
    {
        Width += Scaled(4.0f) + MeasureText("· modified", EUIFont::Small);
    }
    return Width;
}

void SUI::LayoutStatus()
{
    const MUIContext& Context = MUIContext::Get();
    const FString Name = Context.GetLayoutName();
    const FStringView Modified = "· modified";
    const float Width = GetLayoutStatusWidth();
    const float Right = ImGui::GetWindowContentRegionMax().x;
    if (ImGui::GetCursorPosX() < Right - Width)
    {
        ImGui::SetCursorPosX(Right - Width);
    }
    const SUIFontScope Scope(EUIFont::Small);
    Text("Layout:", EUITone::Faint);
    SameLine(Scaled(4.0f));
    Text(Name);
    if (Context.IsLayoutModified())
    {
        SameLine(Scaled(4.0f));
        Text(Modified, EUITone::Faint);
    }
}
