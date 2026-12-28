#include "EditorFramework/Graphs/Widgets/WGraphWidget.h"

#include "Authoring/Graphs/Libraries/LGraphLayoutLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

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

FVector2 WGraphWidget::GetRoom(FVector2 Size)
{
    return Size * (1.0f / LUILibrary::Scaled(1.0f)) - FVector2(0.0f, LabelHeight);
}

void WGraphWidget::DrawFind(const FGraphPicture& Picture, FGraphViewState& State, float Width)
{
    if (State.bFocusFind)
    {
        LUILibrary::FocusNext();
        State.bFocusFind = false;
    }
    LUILibrary::SetNextWidth(Width);
    const EUITone Tone = State.Found.IsEmpty() && !State.Find.IsEmpty() ? EUITone::Error : EUITone::Normal;
    if (LUILibrary::TextField("Graph.Find", State.Find, "Find in graph", EUIFont::Text, Tone))
    {
        State.Found = FString();
        GoToNext(Picture, State);
    }
    else if (LUILibrary::WasEntered())
    {
        GoToNext(Picture, State);
        State.bFocusFind = true;
    }
    LUILibrary::Tooltip("Find in Graph\nGoes to the boxes with this text in their name, type or place. Enter goes to the next one.");
}

void WGraphWidget::GoToNext(const FGraphPicture& Picture, FGraphViewState& State)
{
    const int32 Next = LGraphPicturesLibrary::FindText(Picture, State.Find, LGraphPicturesLibrary::FindNode(Picture, State.Found));
    State.Found = Next == IndexNone ? FString() : Picture.Nodes[Next].Id;
    State.Chosen = Next == IndexNone ? TArray<FString>() : TArray<FString>{State.Found};
    State.bGoToFound = Next != IndexNone;
}

int32 WGraphWidget::Draw(FName Kind, IEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State, FVector2 Size)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const MUIIdScope Scope("Graph");
    int32 Hovered = IndexNone;
    bool bClicked = false;
    {
        const WUICanvasWidget Canvas("Canvas", Size);
        MoveView(Canvas, Picture, State);
        FUICanvasView View = State.View;
        View.Zoom *= LUILibrary::Scaled(1.0f);
        const FVector2 Room = Canvas.GetSize();
        Hovered = Canvas.IsHovered() ? LGraphPicturesLibrary::FindAt(Picture, View.ToContent(Canvas.GetMousePosition(), Room)) : IndexNone;
        bClicked = Canvas.WasClicked() && State.Dragged <= ClickRoom;
        if (Canvas.WasRightClicked())
        {
            State.MenuNode = Hovered == IndexNone ? FString() : Picture.Nodes[Hovered].Id;
            LUILibrary::OpenPopupMenu(MenuId);
        }
        if (Hovered != IndexNone)
        {
            ShowTooltip(Picture.Nodes[Hovered]);
        }
        DrawPicture(Canvas, Picture, State, View, Hovered, nullptr);

        // The labels stay on a strip at the top, which the boxes scroll under
        const float Side = LUILibrary::Scaled(10.0f);
        const float Top = LUILibrary::Scaled(6.0f);
        if (!Picture.LeftLabel.IsEmpty() || !Picture.RightLabel.IsEmpty())
        {
            Canvas.FillRect(FVector2(), FVector2(Room.X, LUILibrary::Scaled(LabelHeight)), Colors.Field);
            Canvas.Text(FVector2(Side, Top), Picture.LeftLabel, Colors.TextFaint);
            Canvas.Text(FVector2(Room.X - LUILibrary::MeasureText(Picture.RightLabel) - Side, Top), Picture.RightLabel, Colors.TextFaint);
        }
    }
    DrawMenu(Kind, Editor, Picture, State);
    return bClicked ? Hovered : IndexNone;
}

void WGraphWidget::DrawPicture(const WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphViewState& State, const FUICanvasView& View, int32 Hovered,
    const FGraphEditing* Editing)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Room = Canvas.GetSize();
    Canvas.FillRect(FVector2(), Room, Colors.Field);
    {
        const MUIFontScope Font(EUIFont::Text, State.View.Zoom);
        for (const FGraphCommentView& Comment : Picture.Comments)
        {
            DrawComment(Canvas, Comment, State, View);
        }
    }
    {
        const MUIFontScope Font(EUIFont::Text, State.View.Zoom);
        for (const FGraphLinkView& Link : Picture.Links)
        {
            DrawLink(Canvas, Picture, Link, State, View);
        }

        // The boxes that say what is wrong come last, so that no other box hides the text below them
        for (const bool bProblem : {false, true})
        {
            for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
            {
                if (bProblem != Picture.Nodes[Index].Problem.IsEmpty())
                {
                    DrawNode(Canvas, Picture.Nodes[Index], State, View, Index == Hovered, Editing);
                }
            }
        }
    }
    if (State.View.Zoom != 1.0f)
    {
        const FVector2 Corner = FVector2(LUILibrary::Scaled(10.0f), Room.Y - LUILibrary::GetLineHeight(EUIFont::Text) - LUILibrary::Scaled(6.0f));
        Canvas.Text(Corner, FString::Format("{:.0f} %", State.View.Zoom * 100.0f), Colors.TextFaint);
    }
}

void WGraphWidget::ReadKeys(const WUICanvasWidget& Canvas, FGraphViewState& State)
{
    if (Canvas.IsHovered() || LUILibrary::IsPanelFocused())
    {
        LUILibrary::HoldShortcut("Ctrl F");
        State.bFocusFind |= LUILibrary::IsShortcutPressed("Ctrl F");
    }
    if (Canvas.IsHovered())
    {
        LUILibrary::HoldShortcut("F");
        LUILibrary::HoldShortcut("Home");
        State.bFit |= LUILibrary::IsShortcutPressed("F");
        State.bCentered |= LUILibrary::IsShortcutPressed("Home");
    }
}

void WGraphWidget::ShowFound(const FGraphPicture& Picture, FGraphViewState& State, FVector2 Room)
{
    FUICanvasView& View = State.View;
    if (const int32 Found = State.bGoToFound ? LGraphPicturesLibrary::FindNode(Picture, State.Found) : IndexNone; Found != IndexNone)
    {
        // A box that shows already stays where it is
        const FGraphNodeView& Node = Picture.Nodes[Found];
        const FVector2 Offset = (Node.Place - View.Center) * View.Zoom;
        const FVector2 Reach = (Room - Node.Size * View.Zoom) * 0.5f;
        if (LMathLibrary::Abs(Offset.X) > Reach.X || LMathLibrary::Abs(Offset.Y) > Reach.Y - LabelHeight)
        {
            View.Center = Node.Place;
            State.bCentered = false;
        }
    }
    State.bGoToFound = false;
}

void WGraphWidget::ReadWheel(const WUICanvasWidget& Canvas, FGraphViewState& State, FVector2 Room, bool bScrolls)
{
    const float Wheel = Canvas.GetWheel();
    if (Wheel == 0.0f)
    {
        return;
    }
    State.bCentered = false;
    if (bScrolls && !LUILibrary::IsCtrlDown())
    {
        State.View.Pan(LUILibrary::IsShiftDown() ? FVector2(Wheel * WheelStep, 0.0f) : FVector2(0.0f, Wheel * WheelStep));
        return;
    }
    State.ZoomTurn += Wheel;
    while (LMathLibrary::Abs(State.ZoomTurn) >= 1.0f)
    {
        const bool bLarger = State.ZoomTurn > 0.0f;
        State.View.ZoomAt(Canvas.GetMousePosition() * (1.0f / LUILibrary::Scaled(1.0f)), Room, LGraphPicturesLibrary::StepZoom(State.View.Zoom, bLarger));
        State.ZoomTurn -= bLarger ? 1.0f : -1.0f;
    }
}

void WGraphWidget::MoveView(const WUICanvasWidget& Canvas, const FGraphPicture& Picture, FGraphViewState& State)
{
    const float Unit = LUILibrary::Scaled(1.0f);
    const FVector2 Room = Canvas.GetSize() * (1.0f / Unit);
    FUICanvasView& View = State.View;
    FVector2 Min;
    FVector2 Max;
    LGraphPicturesLibrary::GetBounds(Picture, Min, Max);
    ReadKeys(Canvas, State);
    if (State.bFit)
    {
        const FVector2 Margin = FVector2(LabelHeight, LabelHeight);
        View.Zoom = LGraphPicturesLibrary::FitZoom(Max - Min, Room - Margin * 2.0f);
        View.Center = (Min + Max) * 0.5f;
        State.bFit = false;
        State.bCentered = false;
    }
    else if (State.bCentered)
    {
        // The main box is in the middle when both sides fit around it, otherwise all columns together are. Columns wider
        // than the room get smaller until they fit, and their top stays at the top
        const FVector2 Placed = Room - FVector2(0.0f, LabelHeight);
        View.Zoom = LGraphPicturesLibrary::FitZoom(FVector2(Max.X - Min.X, 0.0f), Room);
        const bool bLong = Max.Y > Placed.Y * 0.5f;
        const bool bMiddle = LMathLibrary::Max(-Min.X, Max.X) * 2.0f <= Room.X;
        View.Center = FVector2(bMiddle ? 0.0f : (Min.X + Max.X) * 0.5f, bLong ? (Placed.Y / View.Zoom - Placed.Y) * 0.5f : 0.0f) - FVector2(0.0f, LabelHeight * 0.5f / View.Zoom);
    }

    ShowFound(Picture, State, Room);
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
    ReadWheel(Canvas, State, Room, true);
    if (!State.bCentered)
    {
        // Never so far that all boxes are gone
        View.Center = FVector2(LMathLibrary::Clamp(View.Center.X, Min.X, Max.X), LMathLibrary::Clamp(View.Center.Y, Min.Y, Max.Y));
    }
}

// The space around the text of an arrow, and how wide a problem on it is, in points at the zoom 1
static constexpr FVector2 LabelSpace = FVector2(7.0f, 3.0f);
static constexpr float ProblemWidth = 170.0f;

void WGraphWidget::MeasureLabels(FGraphPicture& Picture)
{
    static constexpr float MostLabel = 230.0f;
    const float Unit = LUILibrary::Scaled(1.0f);
    for (FGraphLinkView& Link : Picture.Links)
    {
        if (!Link.bArrow || (Link.Label.IsEmpty() && Link.Problem.IsEmpty()))
        {
            continue;
        }
        FVector2 Words;
        if (!Link.Label.IsEmpty())
        {
            Words = FVector2(LMathLibrary::Min(LUILibrary::MeasureText(Link.Label, EUIFont::Text) / Unit + 2.0f, MostLabel), LUILibrary::GetLineHeight(EUIFont::Text) / Unit);
        }
        if (!Link.Problem.IsEmpty())
        {
            // Measured a little narrower, as letters of another zoom can be wider
            Words.X = LMathLibrary::Max(Words.X, ProblemWidth);
            Words.Y += WUICanvasWidget::MeasureWrapped(Link.Problem, Words.X * 0.95f * Unit) / Unit;
        }
        Link.LabelSize = Words + LabelSpace * 2.0f;
    }
}

void WGraphWidget::DrawArrowHead(const WUICanvasWidget& Canvas, FVector2 From, FVector2 To, float Size, FColor Color)
{
    const FVector2 Way = To - From;
    const float Length = Way.Length();
    if (Length > 0.01f)
    {
        const FVector2 Along = Way * (Size / Length);
        const FVector2 Side = FVector2(-Along.Y, Along.X) * 0.45f;
        const FVector2 Corners[] = {To, To - Along + Side, To - Along - Side};
        Canvas.FillConvex(Corners, Color);
    }
}

void WGraphWidget::DrawArrow(const WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphLinkView& Link, const FGraphViewState& State, const FUICanvasView& View)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const FVector2 Room = Canvas.GetSize();
    const bool bChosen = !Link.Id.IsEmpty() && State.Chosen.Contains(Link.Id);
    const FColor Plain = Link.bLit ? LUIStylesLibrary::GetHueColor(Style, EUIHue::Gold) : Colors.TextQuiet;
    const FColor Bright = Link.bBroken ? Colors.Error : (bChosen ? Colors.Accent : Plain);
    const FColor Color = State.Find.IsEmpty() ? Bright : Bright.WithAlpha(FaintAlpha);
    TArray<FVector2> Points = LGraphPicturesLibrary::MakeArrow(Picture, Link);
    for (FVector2& Point : Points)
    {
        Point = View.ToCanvas(Point, Room);
    }

    // The line ends in the head, so that its corner stays sharp
    const FVector2 End = Points.Last();
    const FVector2 Before = Points[Points.Num() - 2];
    const float Head = ArrowHead * View.Zoom;
    const FVector2 Way = End - Before;
    Points.Last() = Way.Length() > Head ? End - Way * (Head * 0.7f / Way.Length()) : End;
    const float Thickness = LMathLibrary::Max((bChosen || Link.bLit ? 2.6f : 1.6f) * LMathLibrary::Min(View.Zoom, LUILibrary::Scaled(1.0f)), 1.0f);
    Canvas.Polyline(Points, Color, Thickness);
    DrawArrowHead(Canvas, Before, End, Head, Color);
    for (const FVector2& Bend : Link.Bends)
    {
        Canvas.FillCircle(View.ToCanvas(Bend, Room), (bChosen ? 5.0f : 3.0f) * View.Zoom, Color);
    }
    if ((!Link.Label.IsEmpty() || !Link.Problem.IsEmpty()) && State.View.Zoom >= LeastTextZoom)
    {
        const FVector2 Middle = View.ToCanvas(LGraphPicturesLibrary::GetLabelPlace(Picture, Link), Room);
        const FVector2 Half = Link.LabelSize * (0.5f * View.Zoom);
        Canvas.Record("GraphArrow", Link.Id.IsEmpty() ? Link.Label : Link.Id, Middle - Half, Middle + Half, "Panel, Line, Text", false);
        Canvas.FillRect(Middle - Half, Middle + Half, Link.Problem.IsEmpty() ? Colors.PanelHeader : Colors.ChipError, 4.0f * View.Zoom);
        Canvas.StrokeRect(Middle - Half, Middle + Half, bChosen || Link.bLit || Link.bBroken ? Color : Colors.Line, LUILibrary::Scaled(1.0f), 4.0f * View.Zoom);
        FVector2 Words = Middle - Half + LabelSpace * View.Zoom;
        if (!Link.Label.IsEmpty())
        {
            Canvas.TextInBox(Words, Middle + Half, Link.Label, State.Find.IsEmpty() ? Colors.Text : Color);
            Words.Y += LUILibrary::GetLineHeight(EUIFont::Text) / LUILibrary::Scaled(1.0f) * View.Zoom;
        }
        if (!Link.Problem.IsEmpty())
        {
            (void)Canvas.TextWrapped(Words, (Link.LabelSize.X - LabelSpace.X * 2.0f) * View.Zoom, Link.Problem, State.Find.IsEmpty() ? Colors.ChipErrorText : Color);
        }
    }
}

void WGraphWidget::DrawLink(const WUICanvasWidget& Canvas, const FGraphPicture& Picture, const FGraphLinkView& Link, const FGraphViewState& State, const FUICanvasView& View)
{
    if (Link.bArrow)
    {
        DrawArrow(Canvas, Picture, Link, State, View);
        return;
    }
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const FGraphNodeView& FromNode = Picture.Nodes[Link.From];
    const FGraphNodeView& ToNode = Picture.Nodes[Link.To];
    const FVector2 Room = Canvas.GetSize();
    const FVector2 From = View.ToCanvas(LGraphPicturesLibrary::GetLinkPlace(FromNode, Link.Out, false), Room);
    const FVector2 To = View.ToCanvas(LGraphPicturesLibrary::GetLinkPlace(ToNode, Link.In, true), Room);
    const float Out = LGraphPicturesLibrary::NodeSize.X * View.Zoom;
    const bool bStraight = Link.Bends.IsEmpty() && !LGraphPicturesLibrary::GoesBack(Picture, Link);
    if (bStraight && (LMathLibrary::Max(From.Y, To.Y) < 0.0f || LMathLibrary::Min(From.Y, To.Y) > Room.Y || LMathLibrary::Max(From.X, To.X) + Out < 0.0f
        || LMathLibrary::Min(From.X, To.X) - Out > Room.X))
    {
        return;
    }
    const bool bChosen = !Link.Id.IsEmpty() && State.Chosen.Contains(Link.Id);
    const bool bBroken = Link.bBroken || (Link.Id.IsEmpty() && (FromNode.bBroken || ToNode.bBroken));
    const FColor Plain = FromNode.Pins.IsValidIndex(Link.Out) ? LUIStylesLibrary::GetHueColor(Style, FromNode.Pins[Link.Out].Hue) : Colors.TextDim;
    const FColor Bright = bBroken ? Colors.Error : (Link.bStrong || bChosen ? Colors.Accent : (Link.bLit ? LUIStylesLibrary::GetHueColor(Style, EUIHue::Gold) : Plain));
    const FColor Color = State.Find.IsEmpty() ? Bright : Bright.WithAlpha(FaintAlpha);
    const float Width = bChosen ? 3.0f : (Link.bLit ? 2.6f : (Link.bStrong ? 1.8f : 1.3f));
    const float Thickness = LMathLibrary::Max(Width * LMathLibrary::Min(View.Zoom, LUILibrary::Scaled(1.0f)), 1.0f);
    if (!bStraight)
    {
        TArray<FVector2> Points = LGraphPicturesLibrary::MakeLine(Picture, Link);
        for (FVector2& Point : Points)
        {
            Point = View.ToCanvas(Point, Room);
        }
        Canvas.Polyline(Points, Color, Thickness);
        for (const FVector2& Bend : Link.Bends)
        {
            Canvas.FillCircle(View.ToCanvas(Bend, Room), (bChosen ? 5.0f : 3.0f) * View.Zoom, Color);
        }
        return;
    }
    const TArray<FVector2> Points = LGraphPicturesLibrary::MakeLine(From, To, LGraphPicturesLibrary::NodeSize.X * 0.5f * View.Zoom);

    // Thousands of lines can leave one box, each longer than the canvas. A line only goes up or only goes down, so the part
    // of it that shows is in one piece
    const auto IsPartShown = [&Points, &Room](int32 Index)
    {
        return LMathLibrary::Max(Points[Index].Y, Points[Index + 1].Y) >= 0.0f && LMathLibrary::Min(Points[Index].Y, Points[Index + 1].Y) <= Room.Y;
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

void WGraphWidget::ShowTooltip(const FGraphNodeView& Node)
{
    LUILibrary::Tooltip(Node.Problem.IsEmpty() ? Node.Tooltip : FString::Format("{}\n\n{}", Node.Tooltip, Node.Problem));
}

void WGraphWidget::DrawNode(const WUICanvasWidget& Canvas, const FGraphNodeView& Node, const FGraphViewState& State, const FUICanvasView& View, bool bHovered,
    const FGraphEditing* Editing)
{
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Center = View.ToCanvas(Node.Place, Room);
    const FVector2 Half = Node.Size * (0.5f * View.Zoom);
    const FVector2 Min = Center - Half;
    const FVector2 Max = Center + Half;
    if (Max.X < 0.0f || Max.Y < 0.0f || Min.X > Room.X || Min.Y > Room.Y)
    {
        return;
    }
    Canvas.Record("GraphNode", Node.Id.IsEmpty() ? Node.Title : Node.Id, Min, Max, "Panel, Line, Text", bHovered);
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const bool bFaint = !State.Find.IsEmpty() && !LGraphPicturesLibrary::Matches(Node, State.Find);
    const auto Fade = [bFaint](FColor Color)
    {
        return bFaint ? Color.WithAlpha(FaintAlpha) : Color;
    };
    const bool bFound = !Node.Id.IsEmpty() && State.Chosen.Contains(Node.Id);
    const float Scale = View.Zoom;
    const float Rounding = 4.0f * Scale;
    const FColor Fill = Node.bMain ? Colors.ChipAccent : (Node.bBroken && Node.Problem.IsEmpty() ? Colors.ChipError : (bHovered ? Colors.Hover : Colors.Panel));
    const FColor Edge = Node.bMain || bFound ? Colors.Accent : (Node.bBroken ? (Node.Problem.IsEmpty() ? Colors.DangerLine : Colors.Error) : Colors.Line);
    const bool bText = State.View.Zoom >= LeastTextZoom;

    // What is wrong stands on a strip that goes out below the box
    static constexpr float StripHeight = 22.0f;
    FVector2 Whole = Max;
    if (!Node.Problem.IsEmpty() && bText && !bFaint)
    {
        Whole.Y += StripHeight * Scale;
        Canvas.FillRect(FVector2(Min.X, Max.Y - Rounding), Whole, Colors.ChipError, Rounding);
        Canvas.TextInBox(FVector2(Min.X + LGraphLayoutLibrary::Side * Scale, Max.Y + 3.0f * Scale), FVector2(Max.X - 6.0f * Scale, Whole.Y), Node.Problem, Colors.ChipErrorText);
    }

    // The fill stays solid, so that no line shows through a faint box
    Canvas.FillRect(Min, Max, bFaint ? Colors.Field : Fill, Rounding);

    // A box with a detail has two lines of text. Others have a title in the color of their type, with the pins and the lines below it
    const bool bCard = Node.Detail.IsEmpty();
    if (bCard && Node.Hue != EUIHue::Gray && !bFaint)
    {
        static constexpr uint8 TitleAlpha = 38;
        const FVector2 End = FVector2(Max.X, LMathLibrary::Min(Min.Y + LGraphLayoutLibrary::TitleHeight * Scale, Max.Y));
        Canvas.FillRect(Min, End, LUIStylesLibrary::GetHueColor(Style, Node.Hue).WithAlpha(TitleAlpha), Rounding);
    }
    if (Node.bLit)
    {
        // What runs now has a frame around it, and a line at its bottom says how far it is
        const FColor Gold = LUIStylesLibrary::GetHueColor(Style, EUIHue::Gold);
        const FVector2 Out = FVector2(3.0f, 3.0f) * Scale;
        Canvas.StrokeRect(Min - Out, Whole + Out, Fade(Gold), LMathLibrary::Max(2.0f * Scale, 1.0f), Rounding + Out.X);
        if (Node.Progress.IsSet())
        {
            Canvas.FillRect(FVector2(Min.X, Max.Y - 3.0f * Scale), FVector2(Min.X + (Max.X - Min.X) * LMathLibrary::Clamp(*Node.Progress, 0.0f, 1.0f), Max.Y), Fade(Gold));
        }
    }
    Canvas.StrokeRect(Min, Whole, Fade(Edge), LUILibrary::Scaled(bFound ? 2.0f : 1.0f), Rounding);
    if (Node.bArrows && bHovered && Editing != nullptr && !Editing->bReadOnly)
    {
        // The strip that arrows start at
        const float Strip = LGraphPicturesLibrary::EdgeSize * Scale;
        Canvas.StrokeRect(Min + FVector2(Strip, Strip) * 0.5f, Max - FVector2(Strip, Strip) * 0.5f, Colors.Accent.WithAlpha(FaintAlpha), Strip, Rounding);
    }
    if (Node.bGroup)
    {
        const FVector2 Inner = FVector2(3.0f, 3.0f) * Scale;
        Canvas.StrokeRect(Min + Inner, Max - Inner, Fade(Colors.Line), 1.0f, Rounding);
    }

    const float Middle = bCard ? Min.Y + LGraphLayoutLibrary::TitleHeight * 0.5f * Scale : Center.Y;
    Canvas.Icon(Node.Icon, FVector2(Min.X + 17.0f * Scale, Middle), 16.0f * Scale, Fade(Node.bBroken && Node.Problem.IsEmpty() ? Colors.Error : LUIStylesLibrary::GetHueColor(Style, Node.Hue)));
    const float Left = Min.X + (Node.Icon == EUIIcon::None ? 10.0f : 32.0f) * Scale;
    const float Right = Max.X - 6.0f * Scale;
    const FColor TitleColor = Fade(Node.bBroken && Node.Problem.IsEmpty() ? Colors.ChipErrorText : Colors.Text);
    if (bCard)
    {
        if (bText)
        {
            const float Top = Min.Y + 5.0f * Scale;
            const float Low = Min.Y + LGraphLayoutLibrary::TitleHeight * Scale;
            const float End = Node.bUnfolds && bHovered ? Max.X - LGraphPicturesLibrary::MarkSize * Scale : Right;
            Canvas.TextInBox(FVector2(Left, Top), FVector2(End, Low), Node.Title, TitleColor);
            if (!Node.Subject.IsEmpty())
            {
                const float Start = Left + LUILibrary::MeasureText(Node.Title) + LGraphLayoutLibrary::SubjectGap * Scale;
                Canvas.TextInBox(FVector2(Start, Top), FVector2(LMathLibrary::Max(Start, End), Low), Node.Subject, Fade(Colors.TextMuted));
            }
            if (Node.bUnfolds && bHovered)
            {
                const FVector2 Mark = FVector2(Max.X - LGraphPicturesLibrary::MarkSize * 0.5f * Scale, Min.Y + LGraphPicturesLibrary::MarkSize * 0.55f * Scale);
                Canvas.Icon(Node.bUnfolded ? EUIIcon::ChevronDown : EUIIcon::ChevronRight, Mark, 14.0f * Scale, Colors.TextMuted);
            }
        }
        DrawPins(Canvas, Node, Min, Scale, bFaint, Editing);
        if (Node.PicturePlace.IsSet())
        {
            // Its place stays dark until the picture is there
            const FVector2 Corner = Min + *Node.PicturePlace * Scale;
            const FVector2 End = Corner + FVector2(LGraphLayoutLibrary::PictureSize, LGraphLayoutLibrary::PictureSize) * Scale;
            Canvas.FillRect(Corner, End, Colors.Field, Rounding);
            if (Node.PictureTexture != 0)
            {
                Canvas.ImagePart(Node.PictureTexture, Corner, End, Node.PictureMin, Node.PictureMax, Fade(FColor::White()));
            }
        }
        if (bText && !Node.Note.IsEmpty())
        {
            (void)Canvas.TextWrapped(FVector2(Min.X + 4.0f * Scale, Whole.Y + 4.0f * Scale), Node.Size.X * Scale - 8.0f * Scale, Node.Note, Fade(Colors.TextMuted));
        }
    }
    else if (bText)
    {
        Canvas.TextInBox(FVector2(Left, Min.Y + 3.0f * Scale), FVector2(Right, Center.Y), Node.Title, TitleColor);
        Canvas.TextInBox(FVector2(Left, Center.Y), FVector2(Right, Max.Y - 2.0f * Scale), Node.Detail, Fade(Colors.TextFaint));
    }
}

void WGraphWidget::DrawPins(const WUICanvasWidget& Canvas, const FGraphNodeView& Node, FVector2 Min, float Scale, bool bFaint, const FGraphEditing* Editing)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const float Width = Node.Size.X * Scale;
    const float Zoom = Scale / LUILibrary::Scaled(1.0f);
    const bool bText = Zoom >= LeastTextZoom;
    const auto Fade = [bFaint](FColor Color)
    {
        return bFaint ? Color.WithAlpha(FaintAlpha) : Color;
    };
    for (const FGraphPinView& Pin : Node.Pins)
    {
        const FVector2 Place = Min + Pin.Offset * Scale;
        const FColor Color = Fade(LUIStylesLibrary::GetHueColor(Style, Pin.Hue));
        if (Pin.bLinked)
        {
            // The line ends at the edge of the box, and goes on to the pin in it
            Canvas.Line(FVector2(Pin.bInput ? Min.X : Min.X + Width, Place.Y), Place, Color, LMathLibrary::Max(1.3f * LMathLibrary::Min(Scale, LUILibrary::Scaled(1.0f)), 1.0f));
        }
        if (Pin.bLinks)
        {
            DrawPin(Canvas, Pin, Place, Scale, Color);
            const FVector2 Reach = FVector2(6.0f, 6.0f) * Scale;
            Canvas.Record(Pin.bInput ? "GraphInput" : "GraphOutput", FString::Format("{}.{}", Node.Id, Pin.Name), Place - Reach, Place + Reach, "", false);
        }
        if (bText)
        {
            DrawPinText(Canvas, Node, Pin, Min, Scale, bFaint, Editing);
        }
    }
    for (int32 Index = 0; bText && Index < Node.Lines.Num(); ++Index)
    {
        const FVector2 Corner = Min + (Node.LinesPlace + FVector2(0.0f, LGraphLayoutLibrary::LineHeight * static_cast<float>(Index))) * Scale;
        Canvas.TextInBox(Corner, FVector2(Min.X + Node.LinesEnd * Scale, Corner.Y + LGraphLayoutLibrary::LineHeight * Scale), Node.Lines[Index], Fade(Colors.TextFaint));
    }
}

void WGraphWidget::DrawPinText(const WUICanvasWidget& Canvas, const FGraphNodeView& Node, const FGraphPinView& Pin, FVector2 Min, float Scale, bool bFaint, const FGraphEditing* Editing)
{
    const FVector2 Place = Min + Pin.Offset * Scale;
    const float Width = Node.Size.X * Scale;
    const float Zoom = Scale / LUILibrary::Scaled(1.0f);
    const bool bFields = !bFaint && Editing != nullptr && Editing->DrawField;
    const bool bField = bFields && !Pin.Field.IsEmpty() && !Pin.bLinked;
    const bool bBefore = bFields && !Pin.Before.IsEmpty();
    const auto DrawField = [&](FStringView Field, FStringView Hint, float Start, float End)
    {
        const FVector2 Corner = FVector2(Start, Place.Y - LUILibrary::GetFieldHeight() * Zoom * 0.5f);
        const MUIIdScope Scope(Node.Id);
        const MUIPlacedScope Placed(Canvas.GetOrigin() + Corner, Zoom);
        const MUIDisabledScope Disabled(Editing->bReadOnly);
        Editing->DrawField(Node, Field, Hint, End - Start);
        Canvas.Record("GraphField", FString::Format("{}.{}", Node.Id, Field), Corner, FVector2(End, Corner.Y + LUILibrary::GetFieldHeight() * Zoom), "", false);
    };

    // From the left: what stands beside the pin, then the field. Numbers stand below each other at the right, others fill the space
    const float Gap = LGraphLayoutLibrary::LabelGap * Scale;
    const float First = !Pin.bLinks ? Min.X + LGraphLayoutLibrary::Side * Scale : (Pin.bInput ? Place.X + Gap : Min.X + 6.0f * Scale);
    const float FieldEnd = Min.X + Pin.FieldEnd * Scale;
    float Next = First;
    if (bBefore)
    {
        Next = First + Pin.BeforeWidth * Scale;
        DrawField(Pin.Before, FStringView(), First, Next);
        Next += LGraphLayoutLibrary::FieldGap * Scale;
    }
    else if (!Pin.Label.IsEmpty())
    {
        const float FieldRoom = bField ? (Pin.FieldWidth + LGraphLayoutLibrary::FieldGap) * Scale : 0.0f;
        const float Label = LMathLibrary::Min(LUILibrary::MeasureText(Pin.Label), Width - (LGraphLayoutLibrary::PinInset * Scale + Gap) - FieldRoom - 6.0f * Scale);
        const float Start = Pin.bInput ? First : Place.X - Gap - Label;
        const float Top = Place.Y - 8.0f * Scale;
        Canvas.TextInBox(FVector2(Start, Top), FVector2(Start + Label + 1.0f, Top + LGraphLayoutLibrary::PinHeight * Scale), Pin.Label,
            bFaint ? LUILibrary::GetStyle().Colors.TextMuted.WithAlpha(FaintAlpha) : LUILibrary::GetStyle().Colors.TextMuted);
        Next = Start + Label + LGraphLayoutLibrary::FieldGap * Scale;
    }
    if (bField)
    {
        DrawField(Pin.Field, Pin.Hint, Pin.bFills ? Next : LMathLibrary::Max(Next, FieldEnd - Pin.FieldWidth * Scale), FieldEnd);
    }
}

void WGraphWidget::DrawPin(const WUICanvasWidget& Canvas, const FGraphPinView& Pin, FVector2 Place, float Scale, FColor Color)
{
    const FColor Inside = Pin.bLinked ? Color : LUILibrary::GetStyle().Colors.Field;
    const float Line = LMathLibrary::Max(1.5f * Scale, 1.0f);
    if (!Pin.bRuns)
    {
        Canvas.FillCircle(Place, 5.0f * Scale, Inside);
        Canvas.StrokeCircle(Place, 5.0f * Scale, Color, Line);
        return;
    }

    // It points to the right, the way that the graph runs
    const FVector2 Corners[] = {
        Place + FVector2(-5.0f, -5.5f) * Scale, Place + FVector2(1.0f, -5.5f) * Scale, Place + FVector2(6.5f, 0.0f) * Scale,
        Place + FVector2(1.0f, 5.5f) * Scale, Place + FVector2(-5.0f, 5.5f) * Scale,
    };
    Canvas.FillConvex(Corners, Inside);
    Canvas.Polyline(Corners, Color, Line, true);
}

void WGraphWidget::DrawComment(const WUICanvasWidget& Canvas, const FGraphCommentView& Comment, const FGraphViewState& State, const FUICanvasView& View)
{
    static constexpr uint8 FillAlpha = 28;
    static constexpr uint8 TitleAlpha = 60;
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Min = View.ToCanvas(Comment.Place, Room);
    const FVector2 Max = View.ToCanvas(Comment.Place + Comment.Size, Room);
    if (Max.X < 0.0f || Max.Y < 0.0f || Min.X > Room.X || Min.Y > Room.Y)
    {
        return;
    }
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FColor Color = LUIStylesLibrary::GetHueColor(Style, Comment.Hue);
    const bool bChosen = State.Chosen.Contains(Comment.Id);
    const float Title = LGraphPicturesLibrary::CommentTitle * View.Zoom;
    Canvas.Record("GraphComment", Comment.Text, Min, Max, "Line, Text", false);
    Canvas.FillRect(Min, Max, Color.WithAlpha(FillAlpha), 4.0f * View.Zoom);
    Canvas.FillRect(Min, FVector2(Max.X, Min.Y + Title), Color.WithAlpha(TitleAlpha), 4.0f * View.Zoom);
    Canvas.StrokeRect(Min, Max, bChosen ? Style.Colors.Accent : Color.WithAlpha(FaintAlpha), LUILibrary::Scaled(bChosen ? 2.0f : 1.0f), 4.0f * View.Zoom);
    if (State.View.Zoom >= LeastTextZoom)
    {
        Canvas.TextInBox(Min + FVector2(8.0f, 4.0f) * View.Zoom, FVector2(Max.X, Min.Y + Title), Comment.Text, Style.Colors.Text);
    }
    if (bChosen)
    {
        // The corner that changes its size
        const float Side = LGraphPicturesLibrary::CornerSize * View.Zoom;
        const FVector2 Corner[] = {Max, Max - FVector2(Side, 0.0f), Max - FVector2(0.0f, Side)};
        Canvas.FillConvex(Corner, Style.Colors.Accent);
    }
}

void WGraphWidget::DrawMenu(FName Kind, IEditorContext& Editor, const FGraphPicture& Picture, FGraphViewState& State)
{
    if (!LUILibrary::BeginPopupMenu(MenuId))
    {
        return;
    }
    const int32 Index = LGraphPicturesLibrary::FindNode(Picture, State.MenuNode);
    const bool bNode = Index != IndexNone;
    TArray<FMenuItem> Items;
    FCommandArguments Subject;
    Subject.SetArgument("kind", Kind.GetText());
    if (bNode)
    {
        const FGraphNodeView& Node = Picture.Nodes[Index];
        Subject.SetArgument("node", Node.Id);
        Items.Add(LMenusLibrary::Header(Node.Title));
        if (Node.Asset.IsValid() && !Node.bBroken)
        {
            const FCommandArguments Asset = FCommandArguments().SetArgument("asset", Node.Asset.ToString());
            Subject.SetArgument("asset", Node.Asset.ToString());
            Items.Add(LMenusLibrary::Command(Editor, "asset.open", Asset));
            Items.Add(LMenusLibrary::Command(Editor, "content.browse", Asset));
        }
        Items.Add(LMenusLibrary::Action("Copy Name", EGraphAction::CopyName, false, true, Node.Title));
    }
    else
    {
        FMenuItem All = LMenusLibrary::Action("Show All", EGraphAction::ShowAll);
        All.Shortcut = "F";
        Items.Add(MoveTemp(All));
        FMenuItem Center = LMenusLibrary::Action("Back to the Middle", EGraphAction::Center);
        Center.Shortcut = "Home";
        Items.Add(MoveTemp(Center));
    }

    // What modules add for every graph, then for graphs of this kind
    const FStringView Place = bNode ? "Node" : "Canvas";
    LMenusLibrary::AddExtensions(Items, Editor, FString::Format("Graph.{}", Place), Subject);
    LMenusLibrary::AddExtensions(Items, Editor, FString::Format("Graph.{}.{}", Kind.GetText(), Place), Subject);
    WMenuListWidget::DrawAndRun(Items, [&Editor, &State](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
    {
        if (Item.Type != EMenuItemType::Action)
        {
            return LMenusLibrary::Run(Editor, Item);
        }
        if (Item.Action == static_cast<int32>(EGraphAction::CopyName))
        {
            LUILibrary::CopyToClipboard(Item.Value);
        }
        State.bFit = Item.Action == static_cast<int32>(EGraphAction::ShowAll);
        State.bCentered |= Item.Action == static_cast<int32>(EGraphAction::Center);
        return FString();
    });
    LUILibrary::EndPopupMenu();
}
