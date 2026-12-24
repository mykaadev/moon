#include "Graphs/UI/SGraph.h"

#include "Commands/MCommandArguments.h"
#include "EditorContext/MEditorContext.h"
#include "Graphs/Library/FGraphPictures.h"
#include "Menus/Library/FMenus.h"
#include "Menus/UI/SMenuList.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The height of the labels in the top corners, in points
static constexpr float LabelHeight = 24.0f;

// How far a step of the wheel scrolls, in points
static constexpr float WheelStep = 70.0f;

// How far the mouse may move while a click stays a click, in pixels
static constexpr float ClickRoom = 4.0f;

// Smaller than this, text cannot be read and is left out
static constexpr float LeastTextZoom = 0.5f;

// How much of a box shows that the find field does not look for, from 0 to 255
static constexpr uint8 FaintAlpha = 70;

// The menu's id
static constexpr FStringView MenuId = "GraphMenu";

// What the menu does without a command
enum class EGraphAction : uint8
{
    CopyName, // Puts the name of the box on the clipboard
    ShowAll,  // Shows all boxes
    Center,   // Goes back to the box that the graph is about
};

FVector2 SGraph::GetRoom(FVector2 Size)
{
    return Size * (1.0f / SUI::Scaled(1.0f)) - FVector2(0.0f, LabelHeight);
}

void SGraph::DrawFind(const FGraphPicture& Picture, FGraphViewState& State, float Width)
{
    if (State.bFocusFind)
    {
        SUI::FocusNext();
        State.bFocusFind = false;
    }
    SUI::SetNextWidth(Width);
    const EUITone Tone = State.Found.IsEmpty() && !State.Find.IsEmpty() ? EUITone::Error : EUITone::Normal;
    if (SUI::TextField("Graph.Find", State.Find, "Find in graph", EUIFont::Text, Tone))
    {
        State.Found = FString();
        GoToNext(Picture, State);
    }
    else if (SUI::WasEntered())
    {
        GoToNext(Picture, State);
        State.bFocusFind = true;
    }
    SUI::Tooltip("Find in Graph\nGoes to the boxes with this text in their name, type or place. Enter goes to the next one.");
}

void SGraph::GoToNext(const FGraphPicture& Picture, FGraphViewState& State)
{
    const int32 Next = FGraphPictures::FindText(Picture, State.Find, FGraphPictures::FindNode(Picture, State.Found));
    State.Found = Next == IndexNone ? FString() : Picture.Nodes[Next].Id;
    State.bGoToFound = Next != IndexNone;
}

int32 SGraph::Draw(FName Kind, MEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State, FVector2 Size)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIIdScope Scope("Graph");
    int32 Hovered = IndexNone;
    bool bClicked = false;
    {
        const SUICanvas Canvas("Canvas", Size);
        MoveView(Canvas, Picture, State);
        FUICanvasView View = State.View;
        View.Zoom *= SUI::Scaled(1.0f);
        const FVector2 Room = Canvas.GetSize();
        Hovered = Canvas.IsHovered() ? FGraphPictures::FindAt(Picture, View.ToContent(Canvas.GetMousePosition(), Room)) : IndexNone;
        bClicked = Canvas.WasClicked() && State.Dragged <= ClickRoom;
        if (Canvas.WasRightClicked())
        {
            State.MenuNode = Hovered == IndexNone ? FString() : Picture.Nodes[Hovered].Id;
            SUI::OpenPopupMenu(MenuId);
        }
        if (Hovered != IndexNone)
        {
            SUI::Tooltip(Picture.Nodes[Hovered].Tooltip);
        }
        Canvas.FillRect(FVector2(), Room, Colors.Field);
        for (const FGraphLinkView& Link : Picture.Links)
        {
            DrawLink(Canvas, Picture, Link, View, !State.Find.IsEmpty());
        }
        {
            const SUIFontScope Font(EUIFont::Text, State.View.Zoom);
            for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
            {
                DrawNode(Canvas, Picture.Nodes[Index], State, View, Index == Hovered);
            }
        }

        // The labels stay on a strip at the top, which the boxes scroll under
        const float Side = SUI::Scaled(10.0f);
        const float Top = SUI::Scaled(6.0f);
        if (!Picture.LeftLabel.IsEmpty() || !Picture.RightLabel.IsEmpty())
        {
            Canvas.FillRect(FVector2(), FVector2(Room.X, SUI::Scaled(LabelHeight)), Colors.Field);
            Canvas.Text(FVector2(Side, Top), Picture.LeftLabel, Colors.TextFaint);
            Canvas.Text(FVector2(Room.X - SUI::MeasureText(Picture.RightLabel) - Side, Top), Picture.RightLabel, Colors.TextFaint);
        }
        if (State.View.Zoom != 1.0f)
        {
            Canvas.Text(FVector2(Side, Room.Y - SUI::GetLineHeight(EUIFont::Text) - Top), FString::Format("{:.0f} %", State.View.Zoom * 100.0f), Colors.TextFaint);
        }
    }
    DrawMenu(Kind, Editor, Picture, State);
    return bClicked ? Hovered : IndexNone;
}

void SGraph::MoveView(const SUICanvas& Canvas, const FGraphPicture& Picture, FGraphViewState& State)
{
    const float Unit = SUI::Scaled(1.0f);
    const FVector2 Room = Canvas.GetSize() * (1.0f / Unit);
    FUICanvasView& View = State.View;
    FVector2 Min;
    FVector2 Max;
    FGraphPictures::GetBounds(Picture, Min, Max);
    if (Canvas.IsHovered() || SUI::IsPanelFocused())
    {
        SUI::HoldShortcut("Ctrl F");
        State.bFocusFind |= SUI::IsShortcutPressed("Ctrl F");
    }
    if (Canvas.IsHovered())
    {
        SUI::HoldShortcut("F");
        SUI::HoldShortcut("Home");
        State.bFit |= SUI::IsShortcutPressed("F");
        State.bCentered |= SUI::IsShortcutPressed("Home");
    }
    if (State.bFit)
    {
        const FVector2 Margin = FVector2(LabelHeight, LabelHeight);
        View.Zoom = FGraphPictures::FitZoom(Max - Min, Room - Margin * 2.0f);
        View.Center = (Min + Max) * 0.5f;
        State.bFit = false;
        State.bCentered = false;
    }
    else if (State.bCentered)
    {
        // The main box is in the middle when both sides fit around it, otherwise all columns together are. Columns wider
        // than the room get smaller until they fit, and their top stays at the top
        const FVector2 Placed = Room - FVector2(0.0f, LabelHeight);
        View.Zoom = FGraphPictures::FitZoom(FVector2(Max.X - Min.X, 0.0f), Room);
        const bool bLong = Max.Y > Placed.Y * 0.5f;
        const bool bMiddle = FMath::Max(-Min.X, Max.X) * 2.0f <= Room.X;
        View.Center = FVector2(bMiddle ? 0.0f : (Min.X + Max.X) * 0.5f, bLong ? (Placed.Y / View.Zoom - Placed.Y) * 0.5f : 0.0f) - FVector2(0.0f, LabelHeight * 0.5f / View.Zoom);
    }

    if (const int32 Found = State.bGoToFound ? FGraphPictures::FindNode(Picture, State.Found) : IndexNone; Found != IndexNone)
    {
        // A box that shows already stays where it is
        const FVector2 Place = Picture.Nodes[Found].Place;
        const FVector2 Offset = (Place - View.Center) * View.Zoom;
        const FVector2 Reach = (Room - FGraphPictures::NodeSize * View.Zoom) * 0.5f;
        if (FMath::Abs(Offset.X) > Reach.X || FMath::Abs(Offset.Y) > Reach.Y - LabelHeight)
        {
            View.Center = Place;
            State.bCentered = false;
        }
    }
    State.bGoToFound = false;

    if (Canvas.WasPressed())
    {
        State.Dragged = 0.0f;
    }
    if (Canvas.IsDragging(EUIMouseButton::Left) || Canvas.IsDragging(EUIMouseButton::Middle))
    {
        State.Dragged += Canvas.GetMouseDelta().Length();
        if (State.Dragged > ClickRoom)
        {
            View.Pan(Canvas.GetMouseDelta() * (1.0f / Unit));
            State.bCentered = false;
        }
    }
    if (const float Wheel = Canvas.GetWheel(); Wheel != 0.0f)
    {
        if (SUI::IsCtrlDown())
        {
            State.ZoomTurn += Wheel;
            while (FMath::Abs(State.ZoomTurn) >= 1.0f)
            {
                const bool bLarger = State.ZoomTurn > 0.0f;
                View.ZoomAt(Canvas.GetMousePosition() * (1.0f / Unit), Room, FGraphPictures::StepZoom(View.Zoom, bLarger));
                State.ZoomTurn -= bLarger ? 1.0f : -1.0f;
            }
        }
        else
        {
            View.Pan(SUI::IsShiftDown() ? FVector2(Wheel * WheelStep, 0.0f) : FVector2(0.0f, Wheel * WheelStep));
        }
        State.bCentered = false;
    }
    if (!State.bCentered)
    {
        // Never so far that all boxes are gone
        View.Center = FVector2(FMath::Clamp(View.Center.X, Min.X, Max.X), FMath::Clamp(View.Center.Y, Min.Y, Max.Y));
    }
}

void SGraph::DrawLink(const SUICanvas& Canvas, const FGraphPicture& Picture, const FGraphLinkView& Link, const FUICanvasView& View, bool bFaint)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FGraphNodeView& FromNode = Picture.Nodes[Link.From];
    const FGraphNodeView& ToNode = Picture.Nodes[Link.To];
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Half = FVector2(FGraphPictures::NodeSize.X * 0.5f, 0.0f);
    const FVector2 From = View.ToCanvas(FromNode.Place + Half, Room);
    const FVector2 To = View.ToCanvas(ToNode.Place - Half, Room);
    const float Out = FGraphPictures::NodeSize.X * View.Zoom;
    if (FMath::Max(From.Y, To.Y) < 0.0f || FMath::Min(From.Y, To.Y) > Room.Y || FMath::Max(From.X, To.X) + Out < 0.0f
        || FMath::Min(From.X, To.X) - Out > Room.X)
    {
        return;
    }
    const bool bBroken = FromNode.bBroken || ToNode.bBroken;
    const FColor Bright = bBroken ? Colors.Error : (Link.bStrong ? Colors.Accent : Colors.TextDim);
    const FColor Color = bFaint ? Bright.WithAlpha(FaintAlpha) : Bright;
    const float Thickness = FMath::Max((Link.bStrong ? 1.8f : 1.3f) * FMath::Min(View.Zoom, SUI::Scaled(1.0f)), 1.0f);
    const TArray<FVector2> Points = FGraphPictures::MakeLine(From, To, FGraphPictures::NodeSize.X * 0.5f * View.Zoom);

    // Thousands of lines can leave one box, each longer than the canvas. A line only goes up or only goes down, so the part
    // of it that shows is in one piece
    const auto IsPartShown = [&Points, &Room](int32 Index)
    {
        return FMath::Max(Points[Index].Y, Points[Index + 1].Y) >= 0.0f && FMath::Min(Points[Index].Y, Points[Index + 1].Y) <= Room.Y;
    };
    int32 First = 0;
    int32 Last = Points.Num() - 1;
    while (First < Last && !IsPartShown(First))
    {
        ++First;
    }
    while (Last > First && !IsPartShown(Last - 1))
    {
        --Last;
    }
    if (!bBroken)
    {
        Canvas.Polyline(TArrayView<const FVector2>(Points.GetData() + First, Last - First + 1), Color, Thickness);
        return;
    }
    for (int32 Index = First + First % 2; Index + 1 <= Last; Index += 2)
    {
        Canvas.Line(Points[Index], Points[Index + 1], Color, Thickness);
    }
}

void SGraph::DrawNode(const SUICanvas& Canvas, const FGraphNodeView& Node, const FGraphViewState& State, const FUICanvasView& View, bool bHovered)
{
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Center = View.ToCanvas(Node.Place, Room);
    const FVector2 Half = FGraphPictures::NodeSize * (0.5f * View.Zoom);
    const FVector2 Min = Center - Half;
    const FVector2 Max = Center + Half;
    if (Max.X < 0.0f || Max.Y < 0.0f || Min.X > Room.X || Min.Y > Room.Y)
    {
        return;
    }
    Canvas.Record("GraphNode", Node.Title, Min, Max, "Panel, Line, Text", bHovered);
    const FUIStyle& Style = SUI::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const bool bFaint = !State.Find.IsEmpty() && !FGraphPictures::Matches(Node, State.Find);
    const auto Fade = [bFaint](FColor Color)
    {
        return bFaint ? Color.WithAlpha(FaintAlpha) : Color;
    };
    const bool bFound = !State.Found.IsEmpty() && Node.Id == State.Found;
    const float Scale = View.Zoom;
    const float Rounding = 4.0f * Scale;
    const FColor Fill = Node.bMain ? Colors.ChipAccent : (Node.bBroken ? Colors.ChipError : (bHovered ? Colors.Hover : Colors.Panel));
    const FColor Edge = Node.bMain || bFound ? Colors.Accent : (Node.bBroken ? Colors.DangerLine : Colors.Line);

    // The fill stays solid, so that no line shows through a faint box
    Canvas.FillRect(Min, Max, bFaint ? Colors.Field : Fill, Rounding);
    Canvas.StrokeRect(Min, Max, Fade(Edge), SUI::Scaled(bFound ? 2.0f : 1.0f), Rounding);
    Canvas.Icon(Node.Icon, FVector2(Min.X + 17.0f * Scale, Center.Y), 16.0f * Scale, Fade(Node.bBroken ? Colors.Error : FUIStyles::GetHueColor(Style, Node.Hue)));
    if (State.View.Zoom < LeastTextZoom)
    {
        return;
    }
    const float Left = Min.X + 32.0f * Scale;
    const float Right = Max.X - 6.0f * Scale;
    Canvas.TextInBox(FVector2(Left, Min.Y + 3.0f * Scale), FVector2(Right, Center.Y), Node.Title, Fade(Node.bBroken ? Colors.ChipErrorText : Colors.Text));
    Canvas.TextInBox(FVector2(Left, Center.Y), FVector2(Right, Max.Y - 2.0f * Scale), Node.Detail, Fade(Colors.TextFaint));
}

void SGraph::DrawMenu(FName Kind, MEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State)
{
    if (!SUI::BeginPopupMenu(MenuId))
    {
        return;
    }
    const int32 Index = FGraphPictures::FindNode(Picture, State.MenuNode);
    const bool bNode = Index != IndexNone;
    TArray<FMenuItem> Items;
    MCommandArguments Subject;
    Subject.SetArgument("kind", Kind.GetText());
    if (bNode)
    {
        const FGraphNodeView& Node = Picture.Nodes[Index];
        Subject.SetArgument("node", Node.Id);
        Items.Add(FMenus::Header(Node.Title));
        if (Node.Asset.IsValid() && !Node.bBroken)
        {
            const MCommandArguments Asset = MCommandArguments().SetArgument("asset", Node.Asset.ToString());
            Subject.SetArgument("asset", Node.Asset.ToString());
            Items.Add(FMenus::Command(Editor, "asset.open", Asset));
            Items.Add(FMenus::Command(Editor, "content.browse", Asset));
        }
        Items.Add(FMenus::Action("Copy Name", EGraphAction::CopyName, false, true, Node.Title));
    }
    else
    {
        FMenuItem All = FMenus::Action("Show All", EGraphAction::ShowAll);
        All.Shortcut = "F";
        Items.Add(MoveTemp(All));
        FMenuItem Center = FMenus::Action("Back to the Middle", EGraphAction::Center);
        Center.Shortcut = "Home";
        Items.Add(MoveTemp(Center));
    }

    // What modules add for every graph, then for graphs of this kind
    const FStringView Place = bNode ? "Node" : "Canvas";
    FMenus::AddExtensions(Items, Editor, FString::Format("Graph.{}", Place), Subject);
    FMenus::AddExtensions(Items, Editor, FString::Format("Graph.{}.{}", Kind.GetText(), Place), Subject);
    SMenuList::DrawAndRun(Items, [&Editor, &State](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
    {
        if (Item.Type != EMenuItemType::Action)
        {
            return FMenus::Run(Editor, Item);
        }
        if (Item.Action == static_cast<int32>(EGraphAction::CopyName))
        {
            SUI::CopyToClipboard(Item.Value);
        }
        State.bFit = Item.Action == static_cast<int32>(EGraphAction::ShowAll);
        State.bCentered |= Item.Action == static_cast<int32>(EGraphAction::Center);
        return FString();
    });
    SUI::EndPopupMenu();
}
