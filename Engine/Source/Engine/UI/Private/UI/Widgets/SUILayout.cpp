#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/MUIContext.h"

#include <imgui_internal.h>

void SUI::AlignMiddle(float Height)
{
    // The top of the space and how tall it is, then the widget's top on a whole pixel in its middle
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    float Top = Window->DC.CursorPos.y;
    float Space = ImGui::GetFrameHeight();
    if (Window->DC.MenuBarAppending)
    {
        const ImRect Bar = Window->MenuBarRect();
        Top = Bar.Min.y;
        Space = Bar.GetHeight();
    }
    else if (const ImGuiTable* const Table = ImGui::GetCurrentTable())
    {
        Top = Table->RowPosY1;
        Space = Table->RowMinHeight;
    }
    const float WidgetTop = Top + FMath::Max(0.0f, FMath::Round((Space - Height) * 0.5f));
    ImGui::SetCursorScreenPos(ImVec2(Window->DC.CursorPos.x, WidgetTop));

    // On the same line the line itself moves too, so later measurements match
    if (Window->DC.IsSameLine)
    {
        Window->DC.CursorPosPrevLine.y = WidgetTop;
    }
    Window->DC.CurrLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
    Window->DC.PrevLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
}

void SUI::BeginMiddle(FStringView Id)
{
    // The height the stack had last frame places it; its text starts at its top, as plain lines do
    const float Height = ImGui::GetStateStorage()->GetFloat(ImGui::GetID(FUIImGui::Begin(Id), FUIImGui::End(Id)), 0.0f);
    if (Height > 0.0f)
    {
        AlignMiddle(Height);
    }
    ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
    ImGui::BeginGroup();
}

void SUI::EndMiddle(FStringView Id)
{
    ImGui::EndGroup();
    ImGui::GetStateStorage()->SetFloat(ImGui::GetID(FUIImGui::Begin(Id), FUIImGui::End(Id)), ImGui::GetItemRectSize().y);
}

void SUI::AlignRight(float Width)
{
    // A self-sizing window aligns to content drawn before this line
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const bool bSizesItself = (Window->Flags & ImGuiWindowFlags_AlwaysAutoResize) != 0;
    const float Free = (bSizesItself ? Window->DC.CursorMaxPos.x - Window->DC.CursorPos.x : ImGui::GetContentRegionAvail().x) - Width;
    if (Free > 0.0f)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Free);
    }
}

void SUI::AlignCenter(float Width)
{
    const float Free = ImGui::GetContentRegionAvail().x - Width;
    if (Free > 0.0f)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Free * 0.5f);
    }
}

void SUI::BeginFramedGroup()
{
    // The widgets draw on the upper channel, so the frame can go under them when they are measured
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->ChannelsSplit(2);
    DrawList->ChannelsSetCurrent(1);
    ImGui::BeginGroup();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Scaled(2.0f));
}

void SUI::EndFramedGroup(FColor Fill, FColor Border)
{
    ImGui::SameLine(0.0f, Scaled(2.0f));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::EndGroup();
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->ChannelsSetCurrent(0);
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Fill), Scaled(4.0f));
    DrawList->AddRect(Min, Max, FUIImGui::ToU32(Border), Scaled(4.0f));
    DrawList->ChannelsMerge();
}

void SUI::AlignToFields()
{
    ImGui::AlignTextToFramePadding();
}

void SUI::Indent(float Width)
{
    // ImGui reads a width of 0 as its default indent, so no width means no indent here
    if (Width > 0.0f)
    {
        ImGui::Indent(Scaled(Width));
    }
}

void SUI::Unindent(float Width)
{
    if (Width > 0.0f)
    {
        ImGui::Unindent(Scaled(Width));
    }
}

void SUI::BeginRegion(FStringView Id, FVector2 Size, bool bBorder, FUISite Site)
{
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.LineSoft));
    ImGui::PushID(FUIImGui::Begin(Id), FUIImGui::End(Id));
    ImGui::BeginChild("##Region", ImVec2(Size.X, Size.Y), bBorder ? ImGuiChildFlags_Borders : ImGuiChildFlags_None);
    BeginRecordedWindow("Region", Id, "LineSoft", Site);
}

void SUI::EndRegion()
{
    EndRecordedContainer();
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::PopStyleColor();
}

void SUI::SetNextWidth(float Width)
{
    ImGui::SetNextItemWidth(Width);
}

void SUI::SameLine(float Spacing)
{
    ImGui::SameLine(0.0f, Spacing < 0.0f ? -1.0f : Scaled(Spacing));
}

void SUI::Space(float Height)
{
    ImGui::Dummy(ImVec2(0.0f, Scaled(Height < 0.0f ? GetStyle().Metrics.GroupSpacing : Height)));
}

void SUI::Separator()
{
    ImGui::Separator();
}

void SUI::BeginGroup()
{
    ImGui::BeginGroup();
}

void SUI::EndGroup()
{
    ImGui::EndGroup();
}

FVector2 SUI::GetAvailableSize()
{
    return FUIImGui::FromVec2(ImGui::GetContentRegionAvail());
}

float SUI::Scaled(float Size)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    return Size * Context.GetScale() * Context.GetZoom();
}

float SUI::MeasureText(FStringView Text)
{
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text)).x;
}

float SUI::MeasureText(FStringView Text, EUIFont Font)
{
    const SUIFontScope Scope(Font);
    return MeasureText(Text);
}

float SUI::GetLineHeight(EUIFont Font)
{
    const SUIFontScope Scope(Font);
    return ImGui::GetTextLineHeight();
}

FVector2 SUI::GetWorkPosition()
{
    return FUIImGui::FromVec2(ImGui::GetMainViewport()->WorkPos);
}

FVector2 SUI::GetWorkSize()
{
    return FUIImGui::FromVec2(ImGui::GetMainViewport()->WorkSize);
}

FVector2 SUI::GetDisplaySize()
{
    return FUIImGui::FromVec2(ImGui::GetIO().DisplaySize);
}

FVector2 SUI::GetPixelScale()
{
    return FUIImGui::FromVec2(ImGui::GetIO().DisplayFramebufferScale);
}

float SUI::GetPixelDensity()
{
    return FMath::Max(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f);
}

float SUI::MeasureTextHeight(FStringView Text, float Width)
{
    const SUIFontScope Scope(EUIFont::Text);
    return ImGui::CalcTextSize(FUIImGui::Begin(Text), FUIImGui::End(Text), false, Width).y;
}

float SUI::GetFieldHeight(EUIFont Font)
{
    return GetLineHeight(Font) + ImGui::GetStyle().FramePadding.y * 2.0f;
}

float SUI::GetButtonWidth(FStringView Label, FUIIcon Icon)
{
    const FString Text = IconLabel(Icon, Label);
    return MeasureText(Text) + ImGui::GetStyle().FramePadding.x * 2.0f;
}

FVector2 SUI::GetItemSpacing()
{
    return FUIImGui::FromVec2(ImGui::GetStyle().ItemSpacing);
}

float SUI::GetPanelMargin()
{
    return Scaled(GetStyle().Metrics.WindowPadding.X);
}

FVector2 SUI::GetCentralPosition()
{
    const MUIContext& Context = MUIContext::GetCurrent();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId()))
        {
            return FUIImGui::FromVec2(Central->Pos);
        }
    }
    return GetWorkPosition();
}

FVector2 SUI::GetCentralSize()
{
    const MUIContext& Context = MUIContext::GetCurrent();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId()))
        {
            return FUIImGui::FromVec2(Central->Size);
        }
    }
    return GetWorkSize();
}

bool SUI::GetGameArea(FVector2& OutPosition, FVector2& OutSize)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    OutPosition = Context.bGameInPanel ? Context.GamePosition : GetCentralPosition();
    OutSize = Context.bGameInPanel ? Context.GameSize : GetCentralSize();
    return Context.FramesSinceGame <= 1;
}

void SUI::SetGameArea(FVector2 Position, FVector2 Size)
{
    MUIContext& Context = MUIContext::GetCurrent();
    Context.GamePosition = Position;
    Context.GameSize = Size;
    Context.FramesSinceGame = 0;
    Context.bGameInPanel = true;
}
