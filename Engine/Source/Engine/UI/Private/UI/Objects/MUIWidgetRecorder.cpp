#include "UI/Objects/MUIWidgetRecorder.h"

#include <imgui.h>
#include <imgui_internal.h>

void MUIWidgetRecorder::Start()
{
    bRecording = true;
    bAsked = true;
}

void MUIWidgetRecorder::BeginFrame()
{
    if (!bRecording)
    {
        return;
    }
    // The arrays trade places, so each keeps the memory it grew to
    TArray<FUIWidgetRecord> Ended = MoveTemp(Frame);
    Frame = MoveTemp(LastFrame);
    Frame.Clear();
    LastFrame = MoveTemp(Ended);
    OpenContainers.Clear();

    // A frame in which no one asked ends the recording, and the frames with it
    if (!bAsked)
    {
        bRecording = false;
        Frame.Clear();
        LastFrame.Clear();
    }
    bAsked = false;
}

void MUIWidgetRecorder::AddLastWidget(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site)
{
    const FVector2 Min = FVector2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMin().y);
    const FVector2 Max = FVector2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y);
    const int32 Parent = OpenContainers.IsEmpty() ? -1 : OpenContainers.Last().Index;
    FUIWidgetRecord Widget;
    Widget.Type = Type;
    Widget.Id = FString(GetShownId(Id));
    Widget.Min = Min;
    Widget.Max = Max;
    Widget.Parent = Parent;
    Widget.Layer = Parent == -1 ? GetWindowLayer() : 0;
    Widget.Tokens = Tokens;
    Widget.Site = Site;
    Widget.bHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    Widget.bActive = ImGui::IsItemActive();
    Widget.bDisabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    Widget.bFocused = ImGui::IsItemFocused();
    const bool bBuiltFromLast = !Frame.IsEmpty() && Frame.Last().Parent == Parent && Frame.Last().Min == Min && Frame.Last().Max == Max;
    if (bBuiltFromLast)
    {
        Frame.Last() = MoveTemp(Widget);
    }
    else
    {
        Frame.Add(MoveTemp(Widget));
    }
    GrowContainers(Min, Max);
}

void MUIWidgetRecorder::NameLastWidget(FStringView Name)
{
    // Only the widget the last item is, and only while it has no id of its own
    if (Frame.IsEmpty() || !Frame.Last().Id.IsEmpty())
    {
        return;
    }
    const FVector2 Min = FVector2(ImGui::GetItemRectMin().x, ImGui::GetItemRectMin().y);
    const FVector2 Max = FVector2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y);
    if (Frame.Last().Min == Min && Frame.Last().Max == Max)
    {
        Frame.Last().Id = FString(GetShownId(Name));
    }
}

void MUIWidgetRecorder::BeginContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max, bool bOwnWindow)
{
    const bool bFixedBox = Min != Max;
    const int32 Parent = OpenContainers.IsEmpty() || bOwnWindow ? -1 : OpenContainers.Last().Index;
    FUIWidgetRecord Container;
    Container.Type = Type;
    Container.Id = FString(GetShownId(Id));
    Container.Min = Min;
    Container.Max = Max;
    Container.Parent = Parent;
    Container.Layer = Parent == -1 ? GetWindowLayer() : 0;
    Container.Tokens = Tokens;
    Container.Site = Site;
    Container.bHovered = bFixedBox && ImGui::IsMouseHoveringRect(ImVec2(Min.X, Min.Y), ImVec2(Max.X, Max.Y), false);
    Container.bFocused = bFixedBox && ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
    Frame.Add(MoveTemp(Container));
    if (bFixedBox && Parent != -1)
    {
        GrowContainers(Min, Max);
    }
    FOpenContainer Open;
    Open.Index = Frame.Num() - 1;
    Open.bFixedBox = bFixedBox;
    OpenContainers.Add(Open);
}

int32 MUIWidgetRecorder::AddWidget(FUIWidgetRecord Widget, bool bBehindWindows)
{
    if (Widget.Parent == -1 && bBehindWindows)
    {
        Widget.Layer = -1;
    }
    else if (Widget.Parent == -1 && !OpenContainers.IsEmpty())
    {
        Widget.Parent = OpenContainers.Last().Index;
        GrowContainers(Widget.Min, Widget.Max);
    }
    else if (Widget.Parent == -1)
    {
        Widget.Layer = GetWindowLayer();
    }
    Widget.Id = FString(GetShownId(Widget.Id));
    Frame.Add(MoveTemp(Widget));
    return Frame.Num() - 1;
}

void MUIWidgetRecorder::EndContainer()
{
    if (!OpenContainers.IsEmpty())
    {
        OpenContainers.Pop();
    }
}

FStringView MUIWidgetRecorder::GetShownId(FStringView Text)
{
    const int32 LineEnd = Text.FindChar('\n');
    const FStringView Line = LineEnd == IndexNone ? Text : Text.Left(LineEnd);
    const int32 Hidden = Line.Find("##");
    if (Hidden == IndexNone)
    {
        return Line;
    }
    if (Hidden > 0)
    {
        return Line.Left(Hidden);
    }
    FStringView Rest = Line;
    while (Rest.StartsWith("#"))
    {
        Rest = Rest.RightChop(1);
    }
    return Rest;
}

int32 MUIWidgetRecorder::GetWindowLayer()
{
    // The place of the window's outermost window in the list the UI draws back to front
    ImGuiWindow* const Window = ImGui::GetCurrentWindowRead();
    return Window == nullptr ? 0 : ImGui::FindWindowDisplayIndex(Window->RootWindowDockTree);
}

void MUIWidgetRecorder::GrowContainers(FVector2 Min, FVector2 Max)
{
    // Only the containers inside the nearest fixed box grow; that box holds what is drawn in it
    for (int32 Index = OpenContainers.Num() - 1; Index >= 0; --Index)
    {
        const FOpenContainer& Open = OpenContainers[Index];
        if (Open.bFixedBox)
        {
            break;
        }
        FUIWidgetRecord& Container = Frame[Open.Index];
        if (Container.Min == Container.Max)
        {
            Container.Min = Min;
            Container.Max = Max;
            continue;
        }
        Container.Min = FVector2(LMathLibrary::Min(Container.Min.X, Min.X), LMathLibrary::Min(Container.Min.Y, Min.Y));
        Container.Max = FVector2(LMathLibrary::Max(Container.Max.X, Max.X), LMathLibrary::Max(Container.Max.Y, Max.Y));
    }
}
