#include "UI/Widgets/WUIWindowBarWidget.h"

#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Types/FUIWindowState.h"

bool WUIWindowBarWidget::IsFloating(const ImGuiWindow* Window)
{
    if (Window == nullptr || Window->DockIsActive)
    {
        return false;
    }
    return Window->DockNode != nullptr ? Window->DockNode->IsFloatingNode() : Window->DockId == 0;
}

ImGuiWindowFlags WUIWindowBarWidget::PlaceNext(MUIContext& Context, ImGuiID Id)
{
    FUIWindowState* const State = Context.WindowStates.Find(Id);
    if (State == nullptr)
    {
        return ImGuiWindowFlags_NoCollapse;
    }
    switch (State->Size)
    {
    case EUIWindowSize::Minimized:
        ImGui::SetNextWindowSize(LUIImGuiLibrary::ToVec2(State->Extent), ImGuiCond_Always);
        ImGui::SetNextWindowCollapsed(true, ImGuiCond_Always);
        return ImGuiWindowFlags_NoResize;
    case EUIWindowSize::Maximized:
        ImGui::SetNextWindowPos(GetFullArea().Min, ImGuiCond_Always);
        ImGui::SetNextWindowSize(GetFullArea().GetSize(), ImGuiCond_Always);
        return ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    case EUIWindowSize::Normal:
        break;
    }
    ImGui::SetNextWindowPos(LUIImGuiLibrary::ToVec2(State->Position), ImGuiCond_Always);
    ImGui::SetNextWindowSize(LUIImGuiLibrary::ToVec2(State->Extent), ImGuiCond_Always);
    Context.WindowStates.Remove(Id);
    return ImGuiWindowFlags_NoCollapse;
}

bool WUIWindowBarWidget::Draw(MUIContext& Context, bool bCanClose)
{
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const FUIWindowState* const Found = Context.WindowStates.Find(Window->ID);
    const EUIWindowSize Size = Found != nullptr ? Found->Size : EUIWindowSize::Normal;
    const EPress Press = DrawButtons(Window->TitleBarRect(), Size, bCanClose);
    if (Press == EPress::None || Press == EPress::Close)
    {
        return Press == EPress::Close;
    }

    // From full size to rolled up and back, it returns to the place it had at first
    FUIWindowState& State = Context.WindowStates.FindOrAdd(Window->ID);
    if (Size != EUIWindowSize::Maximized)
    {
        State.Position = LUIImGuiLibrary::FromVec2(Window->Pos);
        State.Extent = LUIImGuiLibrary::FromVec2(Window->SizeFull);
    }
    else if (Press == EPress::Minimize)
    {
        ImGui::SetWindowPos(Window->Name, LUIImGuiLibrary::ToVec2(State.Position));
    }
    State.Size = GetNext(Size, Press);
    return false;
}

bool WUIWindowBarWidget::DrawDock(MUIContext& Context, ImGuiDockNode& Root)
{
    ImGuiDockNode& Corner = FindCorner(Root);
    if (!ImGui::DockNodeBeginAmendTabBar(&Corner))
    {
        return false;
    }

    // Room at the end of the tabs, so that none goes under the buttons
    ImGui::TabItemSpacing("##WindowButtons", ImGuiTabItemFlags_Trailing, LUILibrary::Scaled(ButtonWidth) * 3.0f);
    ImGui::DockNodeEndAmendTabBar();

    const FUIWindowState* const Found = Context.WindowStates.Find(Root.ID);
    const EUIWindowSize Size = Found != nullptr ? Found->Size : EUIWindowSize::Normal;
    const float BarHeight = ImGui::GetFrameHeight();
    ImGui::Begin(Root.HostWindow->Name);
    const EPress Press = DrawButtons(ImRect(Corner.Pos.x, Corner.Pos.y, Corner.Pos.x + Corner.Size.x, Corner.Pos.y + BarHeight), Size, true);
    ImGui::End();
    if (Press == EPress::Minimize || Press == EPress::Maximize)
    {
        FUIWindowState& State = Context.WindowStates.FindOrAdd(Root.ID);
        if (Size != EUIWindowSize::Maximized)
        {
            State.Position = LUIImGuiLibrary::FromVec2(Root.Pos);
        }
        else if (Press == EPress::Minimize)
        {
            ImGui::DockBuilderSetNodePos(Root.ID, LUIImGuiLibrary::ToVec2(State.Position));
        }
        if (Size == EUIWindowSize::Normal)
        {
            State.Extent = LUIImGuiLibrary::FromVec2(Root.Size);
            EachDock(Root, [&State](ImGuiDockNode& Node)
            {
                State.DockSizes.Add(Node.ID, LUIImGuiLibrary::FromVec2(Node.SizeRef));
            });
        }
        State.Size = GetNext(Size, Press);
    }

    // ImGui sizes a dock at the start of the next frame
    const FUIWindowState* const State = Context.WindowStates.Find(Root.ID);
    if (State == nullptr)
    {
        return Press == EPress::Close;
    }
    switch (State->Size)
    {
    case EUIWindowSize::Minimized:
        ImGui::DockBuilderSetNodeSize(Root.ID, ImVec2(State->Extent.X, BarHeight + 1.0f));
        break;
    case EUIWindowSize::Maximized:
        ImGui::DockBuilderSetNodePos(Root.ID, GetFullArea().Min);
        ImGui::DockBuilderSetNodeSize(Root.ID, GetFullArea().GetSize());
        break;
    case EUIWindowSize::Normal:
        EachDock(Root, [State](ImGuiDockNode& Node)
        {
            if (const FVector2* const Kept = State->DockSizes.Find(Node.ID))
            {
                Node.SizeRef = LUIImGuiLibrary::ToVec2(*Kept);
            }
        });
        ImGui::DockBuilderSetNodePos(Root.ID, LUIImGuiLibrary::ToVec2(State->Position));
        ImGui::DockBuilderSetNodeSize(Root.ID, LUIImGuiLibrary::ToVec2(State->Extent));
        Context.WindowStates.Remove(Root.ID);
        break;
    }
    return Press == EPress::Close;
}

void WUIWindowBarWidget::Unroll(MUIContext& Context, ImGuiID Id)
{
    if (FUIWindowState* const State = Context.WindowStates.Find(Id); State != nullptr && State->Size == EUIWindowSize::Minimized)
    {
        State->Size = EUIWindowSize::Normal;
    }
}

WUIWindowBarWidget::EPress WUIWindowBarWidget::DrawButtons(const ImRect& Bar, EUIWindowSize Size, bool bCanClose)
{
    ImGuiContext& Context = *ImGui::GetCurrentContext();
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const float Width = LUILibrary::Scaled(ButtonWidth);
    EPress Press = EPress::None;

    // Over the title bar, which lies outside the part that the content draws in
    ImGui::PushClipRect(Bar.Min, Bar.Max, false);
    const ImGuiNavLayer Layer = Window->DC.NavLayerCurrent;
    Window->DC.NavLayerCurrent = ImGuiNavLayer_Menu;
    ImRect Box(Bar.Max.x - Width * 3.0f, Bar.Min.y + 1.0f, Bar.Max.x - Width * 2.0f, Bar.Max.y - 1.0f);
    Window->DrawList->AddRectFilled(Box.Min, ImVec2(Bar.Max.x - 1.0f, Box.Max.y), ImGui::GetColorU32(ImGuiCol_TitleBg));
    for (const EPress Button : {EPress::Minimize, EPress::Maximize, EPress::Close})
    {
        if (DrawButton(Box, Button, Size, Button != EPress::Close || bCanClose))
        {
            Press = Button;
        }
        Box.TranslateX(Width);
    }
    Window->DC.NavLayerCurrent = Layer;
    ImGui::PopClipRect();

    // A double click beside the tabs and buttons is the maximize button
    const bool bOnBar = Context.HoveredWindow == Window && Context.HoveredId == 0 && Bar.Contains(Context.IO.MousePos);
    if (Press == EPress::None && bOnBar && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
    {
        return Size == EUIWindowSize::Minimized ? EPress::Minimize : EPress::Maximize;
    }
    return Press;
}

bool WUIWindowBarWidget::DrawButton(const ImRect& Box, EPress Press, EUIWindowSize Size, bool bEnabled)
{
    static constexpr const char* Names[] = {"##None", "##Minimize", "##Maximize", "##Close"};
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    const ImGuiID Id = Window->GetID(Names[static_cast<int32>(Press)]);
    if (!ImGui::ItemAdd(Box, Id, nullptr, static_cast<ImGuiItemFlags>(ImGuiItemFlags_NoNavDefaultFocus) | ImGuiItemFlags_NoFocus))
    {
        return false;
    }
    bool bHovered = false;
    bool bHeld = false;
    const bool bPressed = ImGui::ButtonBehavior(Box, Id, &bHovered, &bHeld) && bEnabled;

    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    if (bHovered && bEnabled)
    {
        Window->DrawList->AddRectFilled(Box.Min, Box.Max, LUIImGuiLibrary::ToU32(Press == EPress::Close ? Colors.Error.WithAlpha(150) : Colors.Hover));
    }
    const ImU32 Color = LUIImGuiLibrary::ToU32(!bEnabled ? Colors.TextDim : (bHovered ? Colors.Text : Colors.TextMuted));

    // Lines on whole pixels, as the buttons of the main window
    const float Half = LMathLibrary::Round(LUILibrary::Scaled(4.0f));
    const ImVec2 Middle(LMathLibrary::Floor(Box.GetCenter().x) + 0.5f, LMathLibrary::Floor(Box.GetCenter().y) + 0.5f);
    const ImVec2 Low(Middle.x - Half, Middle.y - Half);
    const ImVec2 High(Middle.x + Half, Middle.y + Half);
    const bool bRestores = (Press == EPress::Minimize && Size == EUIWindowSize::Minimized) || (Press == EPress::Maximize && Size == EUIWindowSize::Maximized);
    ImDrawList& Draw = *Window->DrawList;
    if (Press == EPress::Close)
    {
        Draw.AddLine(Low, High, Color);
        Draw.AddLine(ImVec2(High.x, Low.y), ImVec2(Low.x, High.y), Color);
    }
    else if (bRestores)
    {
        const float Step = LMathLibrary::Round(LUILibrary::Scaled(2.0f));
        Draw.AddRect(ImVec2(Low.x, Low.y + Step), ImVec2(High.x - Step, High.y), Color);
        Draw.AddLine(ImVec2(Low.x + Step, Low.y), ImVec2(High.x, Low.y), Color);
        Draw.AddLine(ImVec2(High.x, Low.y), ImVec2(High.x, High.y - Step), Color);
    }
    else if (Press == EPress::Maximize)
    {
        Draw.AddRect(Low, High, Color);
    }
    else
    {
        Draw.AddLine(ImVec2(Low.x, Middle.y), ImVec2(High.x, Middle.y), Color);
    }

    const FStringView Action = Press == EPress::Minimize ? "Minimize" : "Maximize";
    LUILibrary::Tooltip(Press == EPress::Close ? (bEnabled ? FStringView("Close") : FStringView("This panel stays open")) : (bRestores ? FStringView("Restore") : Action));
    return bPressed;
}

EUIWindowSize WUIWindowBarWidget::GetNext(EUIWindowSize Size, EPress Press)
{
    const EUIWindowSize Asked = Press == EPress::Minimize ? EUIWindowSize::Minimized : EUIWindowSize::Maximized;
    return Size == Asked ? EUIWindowSize::Normal : Asked;
}

ImRect WUIWindowBarWidget::GetFullArea()
{
    // The documents' area, so the main window's bars and panels stay in view
    const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId());
    if (Central != nullptr && Central->IsVisible && Central->Size.x > 0.0f && Central->Size.y > 0.0f)
    {
        return ImRect(Central->Pos, ImVec2(Central->Pos.x + Central->Size.x, Central->Pos.y + Central->Size.y));
    }
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    return ImRect(Viewport->WorkPos, ImVec2(Viewport->WorkPos.x + Viewport->WorkSize.x, Viewport->WorkPos.y + Viewport->WorkSize.y));
}

ImGuiDockNode& WUIWindowBarWidget::FindCorner(ImGuiDockNode& Node)
{
    if (!Node.IsSplitNode())
    {
        return Node;
    }
    ImGuiDockNode& First = *Node.ChildNodes[0];
    ImGuiDockNode& Second = *Node.ChildNodes[1];
    const bool bTakesSecond = Second.IsVisible && (Node.SplitAxis == ImGuiAxis_X || !First.IsVisible);
    return FindCorner(bTakesSecond ? Second : First);
}

void WUIWindowBarWidget::EachDock(ImGuiDockNode& Node, const TFunction<void(ImGuiDockNode&)>& Function)
{
    Function(Node);
    if (Node.IsSplitNode())
    {
        EachDock(*Node.ChildNodes[0], Function);
        EachDock(*Node.ChildNodes[1], Function);
    }
}
