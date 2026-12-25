#include "Graphs/Library/FGraphPictures.h"
#include "Graphs/UI/SGraph.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// How near to a pin, a line or a bend the mouse takes it, in points of the screen
static constexpr float Reach = 8.0f;

// How far the mouse may move while a click stays a click, in pixels
static constexpr float ClickRoom = 4.0f;

// The least size of a comment, in points at the zoom 1
static constexpr FVector2 LeastComment = FVector2(80.0f, 48.0f);

// How far the mouse goes at least for an arrow from a box to itself, in points
static constexpr float LeastLoop = 40.0f;

// The space around a graph that shows as a whole, in points
static constexpr float FitMargin = 30.0f;

/** Place on whole points, so that files hold short numbers */
static FVector2 RoundPlace(FVector2 Place)
{
    return FVector2(FMath::Round(Place.X), FMath::Round(Place.Y));
}

FGraphEvent SGraph::Edit(FGraphPicture Picture, FGraphViewState& State, FVector2 Size, const FGraphEditing& Editing)
{
    const SUIIdScope Scope("Graph");
    const SUICanvas Canvas("Canvas", Size, true);
    const float Unit = SUI::Scaled(1.0f);
    const FVector2 Room = Canvas.GetSize() * (1.0f / Unit);
    ReadKeys(Canvas, State);
    MeasureLabels(Picture);
    const bool bOtherRoom = State.FittedRoom.IsSet() && *State.FittedRoom != Room;
    if (State.bFit || State.bCentered || bOtherRoom)
    {
        const FVector2 Free = Room - FVector2(FitMargin, FitMargin) * 2.0f;
        State.bShowsAll = State.bFit || (State.bShowsAll && !State.bCentered);
        State.View.Zoom = FGraphPictures::FindFirstView(Picture, Free, State.View.Center);
        if (State.bShowsAll)
        {
            FVector2 Min;
            FVector2 Max;
            FGraphPictures::GetBounds(Picture, Min, Max);
            State.View.Zoom = FGraphPictures::FitZoom(Max - Min, Free);
            State.View.Center = (Min + Max) * 0.5f;
        }
        State.bCentered = false;
        State.bFit = false;
        State.FittedRoom = Room;
    }
    const FUICanvasView Fitted = State.View;
    ShowFound(Picture, State, Room);
    ReadWheel(Canvas, State, Room, false);
    if (Canvas.IsDragging(EUIMouseButton::Middle) || Canvas.IsDragging(EUIMouseButton::Right))
    {
        State.View.Pan(Canvas.GetMouseDelta() * (1.0f / Unit));
    }
    if (Canvas.WasPressed() || State.View.Zoom != Fitted.Zoom || State.View.Center != Fitted.Center)
    {
        State.FittedRoom.Reset();
    }
    FUICanvasView View = State.View;
    View.Zoom *= Unit;
    State.DragEnd = View.ToContent(Canvas.GetMousePosition(), Canvas.GetSize());
    FGraphEvent Event = ReadMouse(Canvas, Picture, State, Editing.bReadOnly);
    for (const FString& Type : Editing.DropTypes)
    {
        const FUIDrop Drop = Editing.bReadOnly ? FUIDrop() : Canvas.GetDrop(Type);
        if (Drop.bDropped)
        {
            State.FittedRoom.Reset();
            Event = FGraphEvent();
            Event.Type = EGraphEvent::Drop;
            Event.From = Type;
            Event.Id = Drop.Payload;
            Event.Place = RoundPlace(State.DragEnd);
        }
    }
    const int32 Hovered = Canvas.IsHovered() && State.Drag == EGraphDrag::None ? FGraphPictures::FindAt(Picture, State.DragEnd) : IndexNone;
    int32 PinBox = IndexNone;
    const int32 Pin = Hovered != IndexNone ? FGraphPictures::FindPinAt(Picture, State.DragEnd, Reach / State.View.Zoom, PinBox) : IndexNone;
    if (Pin != IndexNone)
    {
        const FGraphPinView& Shown = Picture.Nodes[PinBox].Pins[Pin];
        SUI::Tooltip(Shown.bRuns || Shown.Type.IsEmpty() ? Shown.Name : FString::Format("{}\n{}", Shown.Name, Shown.Type));
    }
    else if (Hovered != IndexNone && !Editing.bReadOnly && FGraphPictures::FindEdgeAt(Picture, State.DragEnd) == Hovered)
    {
        SUI::Tooltip("Drag from here to another box to draw an arrow");
    }
    else if (Hovered != IndexNone)
    {
        SUI::Tooltip(Picture.Nodes[Hovered].Tooltip);
    }
    ShowDrag(Picture, State);
    DrawPicture(Canvas, Picture, State, View, Hovered, &Editing);
    DrawDrag(Canvas, Picture, State, View, Editing);
    return Event;
}

FGraphEvent SGraph::ReadMouse(const SUICanvas& Canvas, const FGraphPicture& Picture, FGraphViewState& State, bool bReadOnly)
{
    FGraphEvent Event;
    if (Canvas.WasPressed())
    {
        State.Dragged = 0.0f;
    }
    State.Dragged += Canvas.GetMouseDelta().Length();
    if (const int32 Marked = FGraphPictures::FindMarkAt(Picture, State.DragEnd); Marked != IndexNone && State.Drag == EGraphDrag::None && Canvas.WasPressed() && Canvas.IsDragging(EUIMouseButton::Left))
    {
        State.Drag = EGraphDrag::Dropped;
        Event.Type = EGraphEvent::Open;
        Event.Id = Picture.Nodes[Marked].Id;
        return Event;
    }
    const bool bHeld = Canvas.IsDragging(EUIMouseButton::Left);
    if (State.Drag == EGraphDrag::None && Canvas.WasPressed() && bHeld)
    {
        State.DragStart = State.DragEnd;
        BeginDrag(Picture, State, bReadOnly);
    }
    else if (State.Drag != EGraphDrag::None && !bHeld)
    {
        Event = EndDrag(Picture, State);
    }
    if (State.Drag != EGraphDrag::None)
    {
        SUI::HoldShortcut("Escape");
        State.Drag = SUI::IsShortcutPressed("Escape") ? EGraphDrag::Dropped : State.Drag;
    }

    const float Near = Reach / State.View.Zoom;
    if (Canvas.WasDoubleClicked())
    {
        const int32 Node = FGraphPictures::FindAt(Picture, State.DragEnd);
        const int32 Link = Node == IndexNone ? FGraphPictures::FindLinkAt(Picture, State.DragEnd, Near) : IndexNone;
        const bool bComment = Node == IndexNone && Link == IndexNone && FGraphPictures::FindCommentAt(Picture, State.DragEnd) != IndexNone;
        Event = FGraphEvent();
        Event.Place = RoundPlace(State.DragEnd);
        if (Node != IndexNone)
        {
            Event.Type = EGraphEvent::Open;
            Event.Id = Picture.Nodes[Node].Id;
        }
        else if (Link != IndexNone && !bReadOnly)
        {
            // A new bend goes between the two points that it lies between
            Event.Type = EGraphEvent::Bend;
            Event.Id = Picture.Links[Link].Id;
            Event.Bends = Picture.Links[Link].Bends;
            Event.Bends.Insert(Event.Place, FGraphPictures::FindBendPlace(Picture, Picture.Links[Link], State.DragEnd));
        }
        else if (!bComment && !bReadOnly)
        {
            Event.Type = EGraphEvent::Add;
        }
    }
    if (Canvas.WasRightClicked())
    {
        const int32 Node = FGraphPictures::FindAt(Picture, State.DragEnd);
        const int32 Link = Node == IndexNone ? FGraphPictures::FindLinkAt(Picture, State.DragEnd, Near) : IndexNone;
        const int32 Comment = Node == IndexNone && Link == IndexNone ? FGraphPictures::FindCommentAt(Picture, State.DragEnd) : IndexNone;
        Event.Type = EGraphEvent::Menu;
        Event.Place = RoundPlace(State.DragEnd);
        Event.Id = Node != IndexNone ? Picture.Nodes[Node].Id : (Link != IndexNone ? Picture.Links[Link].Id : (Comment != IndexNone ? Picture.Comments[Comment].Id : FString()));
        if (!Event.Id.IsEmpty() && !State.Chosen.Contains(Event.Id))
        {
            State.Chosen = {Event.Id};
        }

        // The pin under the mouse, so that a menu can be about it too
        int32 Box = IndexNone;
        if (const int32 Pin = FGraphPictures::FindPinAt(Picture, State.DragEnd, Reach / State.View.Zoom, Box); Pin != IndexNone && Box == Node)
        {
            const FGraphPinView& Under = Picture.Nodes[Box].Pins[Pin];
            (Under.bInput ? Event.To : Event.From) = Under.Node;
            (Under.bInput ? Event.In : Event.Out) = Under.Name;
        }
    }
    return Event;
}

void SGraph::BeginDrag(const FGraphPicture& Picture, FGraphViewState& State, bool bReadOnly)
{
    const float Near = Reach / State.View.Zoom;
    State.DragIndex = IndexNone;
    State.DragPart = FString();
    State.Moving.Clear();

    // Pins first, as they lie on the edges of the boxes
    int32 Box = IndexNone;
    if (const int32 Pin = FGraphPictures::FindPinAt(Picture, State.DragStart, Near, Box); Pin != IndexNone && !bReadOnly)
    {
        State.Drag = EGraphDrag::Link;
        State.DragPart = Picture.Nodes[Box].Id;
        State.DragIndex = Pin;
        return;
    }
    if (const int32 Edge = FGraphPictures::FindEdgeAt(Picture, State.DragStart); Edge != IndexNone && !bReadOnly)
    {
        State.Drag = EGraphDrag::Link;
        State.DragPart = Picture.Nodes[Edge].Id;
        return;
    }
    FString Id;
    if (const int32 Node = FGraphPictures::FindAt(Picture, State.DragStart); Node != IndexNone)
    {
        Id = Picture.Nodes[Node].Id;
    }
    else
    {
        // The corner of a chosen comment, and the bends of the lines
        for (const FGraphCommentView& Comment : Picture.Comments)
        {
            const FVector2 Offset = Comment.Place + Comment.Size - State.DragStart;
            const bool bCorner = Offset.X >= 0.0f && Offset.Y >= 0.0f && Offset.X + Offset.Y <= FGraphPictures::CornerSize;
            if (bCorner && !bReadOnly && State.Chosen.Contains(Comment.Id))
            {
                State.Drag = EGraphDrag::Resize;
                State.DragPart = Comment.Id;
                return;
            }
        }
        if (const int32 Link = FGraphPictures::FindLinkAt(Picture, State.DragStart, Near); Link != IndexNone)
        {
            const FGraphLinkView& Line = Picture.Links[Link];
            State.Chosen = {Line.Id};
            State.DragPart = Line.Id;
            State.DragIndex = Line.Bends.IndexOfByPredicate([&State, Near](const FVector2& Bend)
            {
                return (Bend - State.DragStart).Length() <= Near;
            });
            State.Drag = State.DragIndex != IndexNone && !bReadOnly ? EGraphDrag::Bend : EGraphDrag::Dropped;
            return;
        }
        if (const int32 Comment = FGraphPictures::FindCommentAt(Picture, State.DragStart); Comment != IndexNone)
        {
            Id = Picture.Comments[Comment].Id;
        }
    }
    const bool bMore = SUI::IsCtrlDown() || SUI::IsShiftDown();
    if (Id.IsEmpty())
    {
        State.Drag = EGraphDrag::Area;
        if (!bMore)
        {
            State.Chosen.Clear();
        }
        return;
    }
    if (State.Chosen.Contains(Id) && bMore)
    {
        (void)State.Chosen.Remove(Id);
        State.Drag = EGraphDrag::Dropped;
        return;
    }
    if (!State.Chosen.Contains(Id))
    {
        State.Chosen = bMore ? State.Chosen : TArray<FString>();
        State.Chosen.Add(Id);
    }
    State.DragPart = Id;
    State.Drag = bReadOnly ? EGraphDrag::Dropped : EGraphDrag::Move;

    // A comment takes what lies in it along
    State.Moving = State.Chosen;
    for (const FGraphCommentView& Comment : Picture.Comments)
    {
        if (!State.Chosen.Contains(Comment.Id))
        {
            continue;
        }
        for (const FString& Part : FGraphPictures::FindWithin(Picture, Comment.Place, Comment.Place + Comment.Size))
        {
            (void)State.Moving.AddUnique(Part);
        }
    }
    for (int32 Index = State.Moving.Num() - 1; Index >= 0; --Index)
    {
        // A chosen link has no place of its own
        const bool bLink = Picture.Links.ContainsByPredicate([&State, Index](const FGraphLinkView& Link)
        {
            return Link.Id == State.Moving[Index];
        });
        if (bLink)
        {
            State.Moving.RemoveAt(Index);
        }
    }
}

FGraphEvent SGraph::EndDrag(const FGraphPicture& Picture, FGraphViewState& State)
{
    const EGraphDrag Drag = State.Drag;
    const bool bMoved = State.Dragged > ClickRoom;
    const FVector2 Way = RoundPlace(State.DragEnd - State.DragStart);
    State.Drag = EGraphDrag::None;
    FGraphEvent Event;
    Event.Id = State.DragPart;
    switch (Drag)
    {
    case EGraphDrag::Area:
        if (bMoved)
        {
            for (const FString& Id : FGraphPictures::FindInside(Picture, State.DragStart, State.DragEnd))
            {
                (void)State.Chosen.AddUnique(Id);
            }
        }
        break;
    case EGraphDrag::Move:
        if (bMoved)
        {
            Event.Type = EGraphEvent::Move;
            Event.Ids = State.Moving;
            Event.Place = Way;
        }
        else if (!SUI::IsCtrlDown() && !SUI::IsShiftDown())
        {
            State.Chosen = {State.DragPart};
        }
        break;
    case EGraphDrag::Link:
        if (bMoved)
        {
            Event = MakeDraggedLink(Picture, State);
            State.Dropped = Event.Type == EGraphEvent::AddLinked ? TOptional<FVector2>(Event.Place) : TOptional<FVector2>();
        }
        else if (State.DragIndex == IndexNone)
        {
            // A click on the edge of a box is one on the box
            State.Chosen = {State.DragPart};
        }
        break;
    case EGraphDrag::Bend:
        if (const FGraphLinkView* const Link = Picture.Links.FindByPredicate([&State](const FGraphLinkView& Each) { return Each.Id == State.DragPart; });
            bMoved && Link != nullptr && Link->Bends.IsValidIndex(State.DragIndex))
        {
            Event.Type = EGraphEvent::Bend;
            Event.Bends = Link->Bends;
            Event.Bends[State.DragIndex] = RoundPlace(Event.Bends[State.DragIndex] + Way);
        }
        break;
    case EGraphDrag::Resize:
        if (const FGraphCommentView* const Comment = Picture.Comments.FindByPredicate([&State](const FGraphCommentView& Each) { return Each.Id == State.DragPart; });
            bMoved && Comment != nullptr)
        {
            Event.Type = EGraphEvent::Resize;
            Event.Place = FVector2(FMath::Max(Comment->Size.X + Way.X, LeastComment.X), FMath::Max(Comment->Size.Y + Way.Y, LeastComment.Y));
        }
        break;
    case EGraphDrag::None:
    case EGraphDrag::Dropped:
        break;
    }
    return Event;
}

FGraphEvent SGraph::MakeDraggedLink(const FGraphPicture& Picture, const FGraphViewState& State)
{
    FGraphEvent Event;
    const int32 Start = FGraphPictures::FindNode(Picture, State.DragPart);
    if (Start != IndexNone && Picture.Nodes[Start].bArrows)
    {
        return MakeDraggedArrow(Picture, State, Start);
    }
    if (Start == IndexNone || !Picture.Nodes[Start].Pins.IsValidIndex(State.DragIndex))
    {
        return Event;
    }
    const FGraphPinView& First = Picture.Nodes[Start].Pins[State.DragIndex];
    int32 Box = IndexNone;
    const int32 Pin = FGraphPictures::FindPinAt(Picture, State.DragEnd, Reach / State.View.Zoom, Box);
    Box = Box == IndexNone ? FGraphPictures::FindAt(Picture, State.DragEnd) : Box;
    if (Box == Start && Pin == IndexNone)
    {
        return Event;
    }

    // Two pins of one side cannot be joined, and a group takes a link only at a pin
    FString Node;
    FString Name;
    if (Box != IndexNone)
    {
        const FGraphNodeView& End = Picture.Nodes[Box];
        if ((Pin != IndexNone && End.Pins[Pin].bInput == First.bInput) || (Pin == IndexNone && End.bGroup))
        {
            return Event;
        }
        Node = Pin != IndexNone ? End.Pins[Pin].Node : End.Id;
        Name = Pin != IndexNone ? End.Pins[Pin].Name : FString();
    }
    Event.Type = Box != IndexNone ? EGraphEvent::Link : EGraphEvent::AddLinked;
    Event.Place = RoundPlace(State.DragEnd);
    Event.From = First.bInput ? Node : First.Node;
    Event.Out = First.bInput ? Name : First.Name;
    Event.To = First.bInput ? First.Node : Node;
    Event.In = First.bInput ? First.Name : Name;
    return Event;
}

FGraphEvent SGraph::MakeDraggedArrow(const FGraphPicture& Picture, const FGraphViewState& State, int32 Start)
{
    FGraphEvent Event;
    const int32 Box = FGraphPictures::FindAt(Picture, State.DragEnd);

    // To the box itself only from its edge to its edge and with a way between, so that a short slip makes nothing
    const bool bSelf = Box == Start && (FGraphPictures::FindEdgeAt(Picture, State.DragEnd) != Start || (State.DragEnd - State.DragStart).Length() < LeastLoop);
    if (bSelf || (Box != IndexNone && !Picture.Nodes[Box].bArrows))
    {
        return Event;
    }
    Event.Type = Box != IndexNone ? EGraphEvent::Link : EGraphEvent::AddLinked;
    Event.Place = RoundPlace(State.DragEnd);
    Event.From = Picture.Nodes[Start].Id;
    Event.To = Box != IndexNone ? Picture.Nodes[Box].Id : FString();
    return Event;
}

void SGraph::ShowDrag(FGraphPicture& Picture, const FGraphViewState& State)
{
    if (State.Dragged <= ClickRoom)
    {
        return;
    }
    const FVector2 Way = RoundPlace(State.DragEnd - State.DragStart);
    if (State.Drag == EGraphDrag::Move)
    {
        for (FGraphNodeView& Node : Picture.Nodes)
        {
            Node.Place = State.Moving.Contains(Node.Id) ? Node.Place + Way : Node.Place;
        }
        for (FGraphCommentView& Comment : Picture.Comments)
        {
            Comment.Place = State.Moving.Contains(Comment.Id) ? Comment.Place + Way : Comment.Place;
        }
        for (FGraphLinkView& Link : Picture.Links)
        {
            const bool bBoth = State.Moving.Contains(Picture.Nodes[Link.From].Id) && State.Moving.Contains(Picture.Nodes[Link.To].Id);
            for (FVector2& Bend : Link.Bends)
            {
                Bend = bBoth ? Bend + Way : Bend;
            }
        }
    }
    for (FGraphLinkView& Link : Picture.Links)
    {
        if (State.Drag == EGraphDrag::Bend && Link.Id == State.DragPart && Link.Bends.IsValidIndex(State.DragIndex))
        {
            Link.Bends[State.DragIndex] = Link.Bends[State.DragIndex] + Way;
        }
    }
    for (FGraphCommentView& Comment : Picture.Comments)
    {
        if (State.Drag == EGraphDrag::Resize && Comment.Id == State.DragPart)
        {
            Comment.Size = FVector2(FMath::Max(Comment.Size.X + Way.X, LeastComment.X), FMath::Max(Comment.Size.Y + Way.Y, LeastComment.Y));
        }
    }
}

void SGraph::DrawDrag(const SUICanvas& Canvas, const FGraphPicture& Picture, const FGraphViewState& State, const FUICanvasView& View,
    const FGraphEditing& Editing)
{
    if (State.Dragged <= ClickRoom && !State.Dropped.IsSet())
    {
        return;
    }
    static constexpr uint8 AreaAlpha = 30;
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Room = Canvas.GetSize();
    const FVector2 Mouse = View.ToCanvas(State.Dropped.IsSet() ? *State.Dropped : State.DragEnd, Room);
    if (State.Drag == EGraphDrag::Area)
    {
        const FVector2 Start = View.ToCanvas(State.DragStart, Room);
        const FVector2 Min = FVector2(FMath::Min(Start.X, Mouse.X), FMath::Min(Start.Y, Mouse.Y));
        const FVector2 Max = FVector2(FMath::Max(Start.X, Mouse.X), FMath::Max(Start.Y, Mouse.Y));
        Canvas.FillRect(Min, Max, Colors.Accent.WithAlpha(AreaAlpha));
        Canvas.StrokeRect(Min, Max, Colors.Accent);
        return;
    }
    const bool bLink = State.Drag == EGraphDrag::Link || State.Dropped.IsSet();
    const int32 Box = bLink ? FGraphPictures::FindNode(Picture, State.DragPart) : IndexNone;
    const bool bArrow = Box != IndexNone && Picture.Nodes[Box].bArrows;
    if (Box == IndexNone || (!bArrow && !Picture.Nodes[Box].Pins.IsValidIndex(State.DragIndex)))
    {
        return;
    }

    // The reason stands at the mouse when the link cannot be made
    const FGraphEvent Link = State.Dropped.IsSet() ? FGraphEvent() : MakeDraggedLink(Picture, State);
    const FString Why = Link.Type == EGraphEvent::Link && Editing.CanLink ? Editing.CanLink(Link) : FString();
    if (bArrow)
    {
        const FGraphNodeView& Start = Picture.Nodes[Box];
        const FVector2 End = State.Dropped.IsSet() ? *State.Dropped : State.DragEnd;
        const FVector2 From = View.ToCanvas(FGraphPictures::FindEdge(Start, Start.Place, End), Room);
        const FColor Color = Why.IsEmpty() ? Colors.Accent : Colors.Error;
        Canvas.Line(From, Mouse, Color, SUI::Scaled(2.0f));
        DrawArrowHead(Canvas, From, Mouse, ArrowHead * View.Zoom, Color);
        if (!Why.IsEmpty())
        {
            SUI::MouseText(Why);
        }
        return;
    }
    const FVector2 Pin = View.ToCanvas(FGraphPictures::GetPinPlace(Picture.Nodes[Box], State.DragIndex, false), Room);
    const bool bInput = Picture.Nodes[Box].Pins[State.DragIndex].bInput;
    const TArray<FVector2> Points = FGraphPictures::MakeLine(bInput ? Mouse : Pin, bInput ? Pin : Mouse, FGraphPictures::NodeSize.X * 0.5f * View.Zoom);
    Canvas.Polyline(Points, Why.IsEmpty() ? Colors.Accent : Colors.Error, SUI::Scaled(2.0f));
    if (!Why.IsEmpty())
    {
        SUI::MouseText(Why);
    }
}
