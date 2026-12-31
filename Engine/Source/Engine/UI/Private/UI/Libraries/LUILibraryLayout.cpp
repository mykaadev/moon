#include "UI/Libraries/LUILibrary.h"

#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Objects/MUIContext.h"

#include <imgui_internal.h>

void LUILibrary::AlignMiddle(float Height)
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
    const float WidgetTop = Top + LMathLibrary::Max(0.0f, LMathLibrary::Round((Space - Height) * 0.5f));
    ImGui::SetCursorScreenPos(ImVec2(Window->DC.CursorPos.x, WidgetTop));

    // On the same line the line itself moves too, so later measurements match
    if (Window->DC.IsSameLine)
    {
        Window->DC.CursorPosPrevLine.y = WidgetTop;
    }
    Window->DC.CurrLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
    Window->DC.PrevLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
}

void LUILibrary::BeginMiddle(FStringView Id)
{
    // The height the stack had last frame places it; its text starts at its top, as plain lines do
    const float Height = ImGui::GetStateStorage()->GetFloat(ImGui::GetID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id)), 0.0f);
    if (Height > 0.0f)
    {
        AlignMiddle(Height);
    }
    ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
    ImGui::BeginGroup();
}

void LUILibrary::EndMiddle(FStringView Id)
{
    ImGui::EndGroup();
    ImGui::GetStateStorage()->SetFloat(ImGui::GetID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id)), ImGui::GetItemRectSize().y);
}

void LUILibrary::AlignRight(float Width)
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

void LUILibrary::AlignCenter(float Width)
{
    const float Free = ImGui::GetContentRegionAvail().x - Width;
    if (Free > 0.0f)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Free * 0.5f);
    }
}

void LUILibrary::BeginFramedGroup()
{
    // The widgets draw on the upper channel, so the frame can go under them when they are measured
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->ChannelsSplit(2);
    DrawList->ChannelsSetCurrent(1);
    ImGui::BeginGroup();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Scaled(2.0f));
}

void LUILibrary::EndFramedGroup(FColor Fill, FColor Border)
{
    ImGui::SameLine(0.0f, Scaled(2.0f));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
    ImGui::EndGroup();
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->ChannelsSetCurrent(0);
    DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Fill), Scaled(4.0f));
    DrawList->AddRect(Min, Max, LUIImGuiLibrary::ToU32(Border), Scaled(4.0f));
    DrawList->ChannelsMerge();
}

void LUILibrary::AlignToFields()
{
    ImGui::AlignTextToFramePadding();
}

void LUILibrary::Indent(float Width)
{
    // ImGui reads a width of 0 as its default indent, so no width means no indent here
    if (Width > 0.0f)
    {
        ImGui::Indent(Scaled(Width));
    }
}

void LUILibrary::Unindent(float Width)
{
    if (Width > 0.0f)
    {
        ImGui::Unindent(Scaled(Width));
    }
}

void LUILibrary::BeginRegion(FStringView Id, FVector2 Size, bool bBorder, FUISite Site)
{
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(GetStyle().Colors.LineSoft));
    ImGui::PushID(LUIImGuiLibrary::Begin(Id), LUIImGuiLibrary::End(Id));
    ImGui::BeginChild("##Region", ImVec2(Size.X, Size.Y), bBorder ? ImGuiChildFlags_Borders : ImGuiChildFlags_None);
    BeginRecordedWindow("Region", Id, "LineSoft", Site);
}

void LUILibrary::EndRegion()
{
    EndRecordedContainer();
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::PopStyleColor();
}

void LUILibrary::SetNextWidth(float Width)
{
    ImGui::SetNextItemWidth(Width);
}

void LUILibrary::SameLine(float Spacing)
{
    ImGui::SameLine(0.0f, Spacing < 0.0f ? -1.0f : Scaled(Spacing));
}

void LUILibrary::Space(float Height)
{
    ImGui::Dummy(ImVec2(0.0f, Scaled(Height < 0.0f ? GetStyle().Metrics.GroupSpacing : Height)));
}

void LUILibrary::Separator()
{
    ImGui::PushStyleColor(ImGuiCol_Separator, LUIImGuiLibrary::ToVec4(GetStyle().Colors.LineSoft));
    ImGui::Separator();
    ImGui::PopStyleColor();
}

void LUILibrary::BeginGroup()
{
    ImGui::BeginGroup();
}

void LUILibrary::EndGroup()
{
    ImGui::EndGroup();
}

FVector2 LUILibrary::GetAvailableSize()
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetContentRegionAvail());
}

float LUILibrary::Scaled(float Size)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    return Size * Context.GetScale() * Context.GetZoom();
}

float LUILibrary::MeasureText(FStringView Text)
{
    return ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text)).x;
}

float LUILibrary::MeasureText(FStringView Text, EUIFont Font)
{
    const MUIFontScope Scope(Font);
    return MeasureText(Text);
}

float LUILibrary::GetLineHeight(EUIFont Font)
{
    const MUIFontScope Scope(Font);
    return ImGui::GetTextLineHeight();
}

FVector2 LUILibrary::GetWorkPosition()
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetMainViewport()->WorkPos);
}

FVector2 LUILibrary::GetWorkSize()
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetMainViewport()->WorkSize);
}

FVector2 LUILibrary::GetDisplaySize()
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetIO().DisplaySize);
}

FVector2 LUILibrary::GetPixelScale()
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetIO().DisplayFramebufferScale);
}

float LUILibrary::GetPixelDensity()
{
    return LMathLibrary::Max(ImGui::GetIO().DisplayFramebufferScale.x, 1.0f);
}

float LUILibrary::MeasureTextHeight(FStringView Text, float Width)
{
    const MUIFontScope Scope(EUIFont::Text);
    return ImGui::CalcTextSize(LUIImGuiLibrary::Begin(Text), LUIImGuiLibrary::End(Text), false, Width).y;
}

float LUILibrary::GetFieldHeight(EUIFont Font)
{
    return GetLineHeight(Font) + ImGui::GetStyle().FramePadding.y * 2.0f;
}

float LUILibrary::GetButtonWidth(FStringView Label, FUIIcon Icon)
{
    const FString Text = IconLabel(Icon, Label);
    return MeasureText(Text) + ImGui::GetStyle().FramePadding.x * 2.0f;
}

FVector2 LUILibrary::GetItemSpacing()
{
    return LUIImGuiLibrary::FromVec2(ImGui::GetStyle().ItemSpacing);
}

float LUILibrary::GetPanelMargin()
{
    return Scaled(GetStyle().Metrics.WindowPadding.X);
}

FVector2 LUILibrary::GetCentralPosition()
{
    const MUIContext& Context = MUIContext::GetCurrent();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId()))
        {
            return LUIImGuiLibrary::FromVec2(Central->Pos);
        }
    }
    return GetWorkPosition();
}

FVector2 LUILibrary::GetCentralSize()
{
    const MUIContext& Context = MUIContext::GetCurrent();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId()))
        {
            return LUIImGuiLibrary::FromVec2(Central->Size);
        }
    }
    return GetWorkSize();
}

bool LUILibrary::GetGameArea(FVector2& OutPosition, FVector2& OutSize)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    OutPosition = Context.bGameInPanel ? Context.GamePosition : GetCentralPosition();
    OutSize = Context.bGameInPanel ? Context.GameSize : GetCentralSize();
    return Context.FramesSinceGame <= 1;
}

void LUILibrary::SetGameArea(FVector2 Position, FVector2 Size)
{
    MUIContext& Context = MUIContext::GetCurrent();
    Context.GamePosition = Position;
    Context.GameSize = Size;
    Context.FramesSinceGame = 0;
    Context.bGameInPanel = true;
}
