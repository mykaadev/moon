#include "EditorFramework/Timeline/Widgets/WTimelineWidget.h"

#include "EditorFramework/Timeline/Libraries/LTimelinesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The height of the ruler and of a row, and the width of the names, in UI pixels
static constexpr float RulerHeight = 22.0f;
static constexpr float RowHeight = 24.0f;
static constexpr float NameWidth = 72.0f;

// The room between two numbers of the ruler, in UI pixels
static constexpr float NumberRoom = 44.0f;

// How far from the end of a range the mouse takes the end, and how far it goes before it drags, in UI pixels
static constexpr float EdgeWidth = 5.0f;
static constexpr float DragStart = 3.0f;

// Half the width of the mark of a moment, in UI pixels
static constexpr float MarkSize = 6.0f;

FTimelineEvents WTimelineWidget::Draw(FStringView Id, FVector2 Size, const FTimelineView& View, FTimelineState& State)
{
    FTimelineEvents Events;
    LUILibrary::BeginRegion(Id, Size);
    DrawCanvas(View, State, Events);
    LUILibrary::EndRegion();
    return Events;
}

void WTimelineWidget::DrawCanvas(const FTimelineView& View, FTimelineState& State, FTimelineEvents& Events)
{
    const bool bNames = View.Tracks.ContainsByPredicate([](const FString& Name) { return !Name.IsEmpty(); });
    FLayout Layout;
    Layout.Ruler = LUILibrary::Scaled(RulerHeight);
    Layout.Row = LUILibrary::Scaled(RowHeight);
    Layout.Left = bNames ? LUILibrary::Scaled(NameWidth) : 0.0f;
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const WUICanvasWidget Canvas("Rows", FVector2(Room.X, LMathLibrary::Max(Room.Y, Layout.Ruler + Layout.Row * static_cast<float>(View.Tracks.Num()))));
    Layout.Width = LMathLibrary::Max(Canvas.GetSize().X - Layout.Left, 1.0f);
    LTimelinesLibrary::Scroll(View, State, 0.0f);
    Layout.Scale = LTimelinesLibrary::GetScale(View, State, Layout.Width);
    const FVector2 Mouse = Canvas.GetMousePosition();
    if (Canvas.IsHovered() && LUILibrary::IsCtrlDown() && Canvas.GetWheel() != 0.0f)
    {
        LTimelinesLibrary::Zoom(View, State, Layout.Width, Mouse.X - Layout.Left, Canvas.GetWheel() > 0.0f ? 1.25f : 0.8f);
    }
    if (Canvas.IsDragging(EUIMouseButton::Middle))
    {
        LTimelinesLibrary::Scroll(View, State, -Canvas.GetMouseDelta().X / Layout.Scale);
    }
    Layout.Scale = LTimelinesLibrary::GetScale(View, State, Layout.Width);

    // What is under the mouse
    ETimelinePart Part = ETimelinePart::None;
    const FTimelineItem* const Hovered = Canvas.IsHovered() || State.Held != ETimelinePart::None ? FindItem(Mouse, View, State, Layout, Part) : nullptr;
    FTimelineSpot Spot;
    Spot.Id = Hovered != nullptr ? Hovered->Id : IndexNone;
    Spot.Track = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor((Mouse.Y - Layout.Ruler) / Layout.Row)), 0, LMathLibrary::Max(View.Tracks.Num() - 1, 0));
    Spot.Time = LMathLibrary::Clamp(State.Left + (Mouse.X - Layout.Left) / Layout.Scale, 0.0f, View.Length);

    DrawRows(Canvas, View, State, Layout);
    for (const FTimelineItem& Item : View.Items)
    {
        DrawItem(Canvas, Item, State, Layout, &Item == Hovered);
    }
    const float Head = Layout.Left + (View.Time - State.Left) * Layout.Scale;
    if (Head >= Layout.Left)
    {
        Canvas.Line(FVector2(Head, 0.0f), FVector2(Head, Canvas.GetSize().Y), LUILibrary::GetStyle().Colors.Accent, LUILibrary::Scaled(1.5f));
        Canvas.FillCircle(FVector2(Head, LUILibrary::Scaled(4.0f)), LUILibrary::Scaled(4.0f), LUILibrary::GetStyle().Colors.Accent);
    }
    Hold(Canvas, View, State, Layout, Spot, Part, Events);
    if (Hovered != nullptr && State.Held == ETimelinePart::None)
    {
        const FString When = Hovered->Length > 0.0f ? FString::Format("{:.2f} s to {:.2f} s", Hovered->Start, Hovered->Start + Hovered->Length)
                                                    : FString::Format("At {:.2f} s", Hovered->Start);
        LUILibrary::Tooltip(FString::Format("{}\n{}{}{}", Hovered->Text, When, Hovered->Problem.IsEmpty() ? "" : "\n", Hovered->Problem));
    }
    FTimelineSpot Snapped = Spot;
    Snapped.Time = LMathLibrary::Min(LTimelinesLibrary::Snap(Spot.Time, LUILibrary::IsAltDown() ? 0.0f : View.Step), View.Length);
    if (Canvas.WasRightClicked() && Mouse.Y > Layout.Ruler)
    {
        Events.Menu = Snapped;
        Events.Chosen = Spot.Id;
    }
    if (Canvas.WasDoubleClicked() && Part == ETimelinePart::Empty)
    {
        Events.Added = Snapped;
    }
}

void WTimelineWidget::DrawRows(const WUICanvasWidget& Canvas, const FTimelineView& View, const FTimelineState& State, const FLayout& Layout)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const float End = LMathLibrary::Min(Layout.Left + (View.Length - State.Left) * Layout.Scale, Size.X);
    Canvas.FillRect(FVector2::Zero(), FVector2(Size.X, Layout.Ruler), Colors.PanelHeader);
    for (int32 Track = 0; Track < View.Tracks.Num(); ++Track)
    {
        const float Top = Layout.Ruler + Layout.Row * static_cast<float>(Track);
        if (Track % 2 == 1)
        {
            Canvas.FillRect(FVector2(0.0f, Top), FVector2(End, Top + Layout.Row), Colors.Hover.WithAlpha(60));
        }
        if (Layout.Left > 0.0f)
        {
            Canvas.TextInBox(FVector2(LUILibrary::Scaled(6.0f), Top + LUILibrary::Scaled(4.0f)), FVector2(Layout.Left, Top + Layout.Row), View.Tracks[Track], Colors.TextMuted);
        }
    }

    const MUIFontScope Small(EUIFont::MonoSmall);

    // A line for each step while they are far enough apart, and a number where there is room
    const float Numbers = LTimelinesLibrary::GetRulerStep(View.Step, Layout.Scale, LUILibrary::Scaled(NumberRoom));
    const float Lines = View.Step > 0.0f ? LTimelinesLibrary::GetRulerStep(View.Step, Layout.Scale, LUILibrary::Scaled(6.0f)) : Numbers;
    const auto GetX = [&State, &Layout](float Time) { return Layout.Left + (Time - State.Left) * Layout.Scale; };
    for (int32 Index = static_cast<int32>(State.Left / Lines); static_cast<float>(Index) * Lines <= View.Length + 0.0001f; ++Index)
    {
        const float X = GetX(static_cast<float>(Index) * Lines);
        if (X > Size.X)
        {
            break;
        }
        if (X >= Layout.Left)
        {
            Canvas.Line(FVector2(X, Layout.Ruler * 0.7f), FVector2(X, Layout.Ruler), Colors.TextFaint);
            Canvas.Line(FVector2(X, Layout.Ruler), FVector2(X, Size.Y), Colors.Line.WithAlpha(110));
        }
    }
    for (int32 Index = static_cast<int32>(State.Left / Numbers); static_cast<float>(Index) * Numbers < View.Length - 0.0001f; ++Index)
    {
        const float Time = static_cast<float>(Index) * Numbers;
        if (const float X = GetX(Time); X >= Layout.Left && X < Size.X)
        {
            Canvas.Text(FVector2(X + LUILibrary::Scaled(3.0f), LUILibrary::Scaled(3.0f)), FString::Format("{:.2f}", Time), Colors.TextMuted);
        }
    }
    Canvas.Line(FVector2(End, 0.0f), FVector2(End, Size.Y), Colors.Line, LUILibrary::Scaled(1.5f));
}

void WTimelineWidget::DrawItem(const WUICanvasWidget& Canvas, const FTimelineItem& Item, const FTimelineState& State, const FLayout& Layout, bool bHovered)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Top = Layout.Ruler + Layout.Row * static_cast<float>(Item.Track);
    const float X = Layout.Left + (Item.Start - State.Left) * Layout.Scale;
    const float Right = X + Item.Length * Layout.Scale;
    const float Mark = LUILibrary::Scaled(MarkSize);
    if (X > Canvas.GetSize().X || LMathLibrary::Max(Right, X + Mark) < Layout.Left)
    {
        return;
    }
    const FColor Border = !Item.Problem.IsEmpty() ? Colors.Error : (Item.bChosen ? Colors.Text : Item.Color);
    const float Thickness = LUILibrary::Scaled(Item.bChosen || !Item.Problem.IsEmpty() ? 1.5f : 1.0f);
    const float Middle = Top + Layout.Row * 0.5f;
    FVector2 Words = FVector2(X + Mark + LUILibrary::Scaled(4.0f), Top + LUILibrary::Scaled(4.0f));
    if (Item.Length > 0.0f)
    {
        const FVector2 Min = FVector2(LMathLibrary::Max(X, Layout.Left), Top + LUILibrary::Scaled(3.0f));
        const FVector2 Max = FVector2(Right, Top + Layout.Row - LUILibrary::Scaled(3.0f));
        Canvas.FillRect(Min, Max, Item.Color.WithAlpha(bHovered || Item.bChosen ? 120 : 80), LUILibrary::Scaled(3.0f));
        Canvas.StrokeRect(Min, Max, Border, Thickness, LUILibrary::Scaled(3.0f));
        Canvas.TextInBox(FVector2(Min.X + LUILibrary::Scaled(6.0f), Words.Y), Max, Item.Text, Colors.Text);
    }
    else if (X >= Layout.Left)
    {
        const FVector2 Points[] = {FVector2(X, Middle - Mark), FVector2(X + Mark, Middle), FVector2(X, Middle + Mark), FVector2(X - Mark, Middle)};
        Canvas.FillConvex(Points, Item.Color.WithAlpha(bHovered || Item.bChosen ? 255 : 200));
        Canvas.Polyline(Points, Border, Thickness, true);
        Canvas.Text(Words, Item.Text, Item.bChosen ? Colors.Text : Colors.TextMuted);
    }
    Canvas.Record("TimelineItem", Item.Text, FVector2(X - Mark, Top), FVector2(LMathLibrary::Max(Right, X + Mark), Top + Layout.Row), "", bHovered);
}

const FTimelineItem* WTimelineWidget::FindItem(FVector2 Mouse, const FTimelineView& View, const FTimelineState& State, const FLayout& Layout, ETimelinePart& OutPart)
{
    OutPart = Mouse.Y < Layout.Ruler ? ETimelinePart::Ruler : (Mouse.X >= Layout.Left ? ETimelinePart::Empty : ETimelinePart::None);
    if (OutPart != ETimelinePart::Empty)
    {
        return nullptr;
    }
    const float Edge = LUILibrary::Scaled(EdgeWidth);
    for (int32 Index = View.Items.Num() - 1; Index >= 0; --Index)
    {
        const FTimelineItem& Item = View.Items[Index];
        const float Top = Layout.Ruler + Layout.Row * static_cast<float>(Item.Track);
        const float X = Layout.Left + (Item.Start - State.Left) * Layout.Scale;
        const float Right = X + Item.Length * Layout.Scale;
        const float Reach = Item.Length > 0.0f ? Edge : LUILibrary::Scaled(MarkSize + 1.0f);
        if (Mouse.Y < Top || Mouse.Y >= Top + Layout.Row || Mouse.X < X - Reach || Mouse.X > Right + Reach)
        {
            continue;
        }

        // The ends of a range that is wide enough to have a middle
        const float Inner = LMathLibrary::Min(Edge, (Right - X) * 0.25f);
        OutPart = ETimelinePart::Body;
        if (Item.Length > 0.0f && Mouse.X > Right - Inner)
        {
            OutPart = ETimelinePart::EndEdge;
        }
        else if (Item.Length > 0.0f && Mouse.X < X + Inner)
        {
            OutPart = ETimelinePart::StartEdge;
        }
        return &Item;
    }
    return nullptr;
}

void WTimelineWidget::Hold(const WUICanvasWidget& Canvas, const FTimelineView& View, FTimelineState& State, const FLayout& Layout, const FTimelineSpot& Spot, ETimelinePart Part, FTimelineEvents& Events)
{
    if (!Canvas.IsDragging(EUIMouseButton::Left))
    {
        State.Held = ETimelinePart::None;
        State.bMoving = false;
        return;
    }
    if (Canvas.WasPressed())
    {
        State.Held = Part;
        State.HeldAt = Spot;
        State.bMoving = false;
        if (Part != ETimelinePart::Ruler)
        {
            Events.Chosen = Spot.Id;
        }
        if (const FTimelineItem* const Item = View.Items.FindByPredicate([&Spot](const FTimelineItem& Each) { return Each.Id == Spot.Id; }); Spot.Id != IndexNone && Item != nullptr)
        {
            State.From.Id = Item->Id;
            State.From.Track = Item->Track;
            State.From.Start = Item->Start;
            State.From.Length = Item->Length;
        }
    }
    if (State.Held == ETimelinePart::Ruler)
    {
        Events.Time = Spot.Time;
        return;
    }
    const float By = Spot.Time - State.HeldAt.Time;
    State.bMoving |= LMathLibrary::Abs(By) * Layout.Scale > LUILibrary::Scaled(DragStart) || Spot.Track != State.HeldAt.Track;
    if (State.IsChanging())
    {
        Events.Changed = LTimelinesLibrary::Drag(View, State.From, State.Held, By, Spot.Track - State.HeldAt.Track, LUILibrary::IsAltDown());
    }
}
