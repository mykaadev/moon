#include "Timeline/UI/STimeline.h"

#include "Timeline/Library/FTimelines.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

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

FTimelineEvents STimeline::Draw(FStringView Id, FVector2 Size, const FTimelineView& View, FTimelineState& State)
{
    FTimelineEvents Events;
    SUI::BeginRegion(Id, Size);
    DrawCanvas(View, State, Events);
    SUI::EndRegion();
    return Events;
}

void STimeline::DrawCanvas(const FTimelineView& View, FTimelineState& State, FTimelineEvents& Events)
{
    const bool bNames = View.Tracks.ContainsByPredicate([](const FString& Name) { return !Name.IsEmpty(); });
    FLayout Layout;
    Layout.Ruler = SUI::Scaled(RulerHeight);
    Layout.Row = SUI::Scaled(RowHeight);
    Layout.Left = bNames ? SUI::Scaled(NameWidth) : 0.0f;
    const FVector2 Room = SUI::GetAvailableSize();
    const SUICanvas Canvas("Rows", FVector2(Room.X, FMath::Max(Room.Y, Layout.Ruler + Layout.Row * static_cast<float>(View.Tracks.Num()))));
    Layout.Width = FMath::Max(Canvas.GetSize().X - Layout.Left, 1.0f);
    FTimelines::Scroll(View, State, 0.0f);
    Layout.Scale = FTimelines::GetScale(View, State, Layout.Width);
    const FVector2 Mouse = Canvas.GetMousePosition();
    if (Canvas.IsHovered() && SUI::IsCtrlDown() && Canvas.GetWheel() != 0.0f)
    {
        FTimelines::Zoom(View, State, Layout.Width, Mouse.X - Layout.Left, Canvas.GetWheel() > 0.0f ? 1.25f : 0.8f);
    }
    if (Canvas.IsDragging(EUIMouseButton::Middle))
    {
        FTimelines::Scroll(View, State, -Canvas.GetMouseDelta().X / Layout.Scale);
    }
    Layout.Scale = FTimelines::GetScale(View, State, Layout.Width);

    // What is under the mouse
    ETimelinePart Part = ETimelinePart::None;
    const FTimelineItem* const Hovered = Canvas.IsHovered() || State.Held != ETimelinePart::None ? FindItem(Mouse, View, State, Layout, Part) : nullptr;
    FTimelineSpot Spot;
    Spot.Id = Hovered != nullptr ? Hovered->Id : IndexNone;
    Spot.Track = FMath::Clamp(static_cast<int32>(FMath::Floor((Mouse.Y - Layout.Ruler) / Layout.Row)), 0, FMath::Max(View.Tracks.Num() - 1, 0));
    Spot.Time = FMath::Clamp(State.Left + (Mouse.X - Layout.Left) / Layout.Scale, 0.0f, View.Length);

    DrawRows(Canvas, View, State, Layout);
    for (const FTimelineItem& Item : View.Items)
    {
        DrawItem(Canvas, Item, State, Layout, &Item == Hovered);
    }
    const float Head = Layout.Left + (View.Time - State.Left) * Layout.Scale;
    if (Head >= Layout.Left)
    {
        Canvas.Line(FVector2(Head, 0.0f), FVector2(Head, Canvas.GetSize().Y), SUI::GetStyle().Colors.Accent, SUI::Scaled(1.5f));
        Canvas.FillCircle(FVector2(Head, SUI::Scaled(4.0f)), SUI::Scaled(4.0f), SUI::GetStyle().Colors.Accent);
    }
    Hold(Canvas, View, State, Layout, Spot, Part, Events);
    if (Hovered != nullptr && State.Held == ETimelinePart::None)
    {
        const FString When = Hovered->Length > 0.0f ? FString::Format("{:.2f} s to {:.2f} s", Hovered->Start, Hovered->Start + Hovered->Length)
                                                    : FString::Format("At {:.2f} s", Hovered->Start);
        SUI::Tooltip(FString::Format("{}\n{}{}{}", Hovered->Text, When, Hovered->Problem.IsEmpty() ? "" : "\n", Hovered->Problem));
    }
    FTimelineSpot Snapped = Spot;
    Snapped.Time = FMath::Min(FTimelines::Snap(Spot.Time, SUI::IsAltDown() ? 0.0f : View.Step), View.Length);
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

void STimeline::DrawRows(const SUICanvas& Canvas, const FTimelineView& View, const FTimelineState& State, const FLayout& Layout)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const float End = FMath::Min(Layout.Left + (View.Length - State.Left) * Layout.Scale, Size.X);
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
            Canvas.TextInBox(FVector2(SUI::Scaled(6.0f), Top + SUI::Scaled(4.0f)), FVector2(Layout.Left, Top + Layout.Row), View.Tracks[Track], Colors.TextMuted);
        }
    }

    const SUIFontScope Small(EUIFont::MonoSmall);

    // A line for each step while they are far enough apart, and a number where there is room
    const float Numbers = FTimelines::GetRulerStep(View.Step, Layout.Scale, SUI::Scaled(NumberRoom));
    const float Lines = View.Step > 0.0f ? FTimelines::GetRulerStep(View.Step, Layout.Scale, SUI::Scaled(6.0f)) : Numbers;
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
            Canvas.Text(FVector2(X + SUI::Scaled(3.0f), SUI::Scaled(3.0f)), FString::Format("{:.2f}", Time), Colors.TextMuted);
        }
    }
    Canvas.Line(FVector2(End, 0.0f), FVector2(End, Size.Y), Colors.Line, SUI::Scaled(1.5f));
}

void STimeline::DrawItem(const SUICanvas& Canvas, const FTimelineItem& Item, const FTimelineState& State, const FLayout& Layout, bool bHovered)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Top = Layout.Ruler + Layout.Row * static_cast<float>(Item.Track);
    const float X = Layout.Left + (Item.Start - State.Left) * Layout.Scale;
    const float Right = X + Item.Length * Layout.Scale;
    const float Mark = SUI::Scaled(MarkSize);
    if (X > Canvas.GetSize().X || FMath::Max(Right, X + Mark) < Layout.Left)
    {
        return;
    }
    const FColor Border = !Item.Problem.IsEmpty() ? Colors.Error : (Item.bChosen ? Colors.Text : Item.Color);
    const float Thickness = SUI::Scaled(Item.bChosen || !Item.Problem.IsEmpty() ? 1.5f : 1.0f);
    const float Middle = Top + Layout.Row * 0.5f;
    FVector2 Words = FVector2(X + Mark + SUI::Scaled(4.0f), Top + SUI::Scaled(4.0f));
    if (Item.Length > 0.0f)
    {
        const FVector2 Min = FVector2(FMath::Max(X, Layout.Left), Top + SUI::Scaled(3.0f));
        const FVector2 Max = FVector2(Right, Top + Layout.Row - SUI::Scaled(3.0f));
        Canvas.FillRect(Min, Max, Item.Color.WithAlpha(bHovered || Item.bChosen ? 120 : 80), SUI::Scaled(3.0f));
        Canvas.StrokeRect(Min, Max, Border, Thickness, SUI::Scaled(3.0f));
        Canvas.TextInBox(FVector2(Min.X + SUI::Scaled(6.0f), Words.Y), Max, Item.Text, Colors.Text);
    }
    else if (X >= Layout.Left)
    {
        const FVector2 Points[] = {FVector2(X, Middle - Mark), FVector2(X + Mark, Middle), FVector2(X, Middle + Mark), FVector2(X - Mark, Middle)};
        Canvas.FillConvex(Points, Item.Color.WithAlpha(bHovered || Item.bChosen ? 255 : 200));
        Canvas.Polyline(Points, Border, Thickness, true);
        Canvas.Text(Words, Item.Text, Item.bChosen ? Colors.Text : Colors.TextMuted);
    }
    Canvas.Record("TimelineItem", Item.Text, FVector2(X - Mark, Top), FVector2(FMath::Max(Right, X + Mark), Top + Layout.Row), "", bHovered);
}

const FTimelineItem* STimeline::FindItem(FVector2 Mouse, const FTimelineView& View, const FTimelineState& State, const FLayout& Layout, ETimelinePart& OutPart)
{
    OutPart = Mouse.Y < Layout.Ruler ? ETimelinePart::Ruler : (Mouse.X >= Layout.Left ? ETimelinePart::Empty : ETimelinePart::None);
    if (OutPart != ETimelinePart::Empty)
    {
        return nullptr;
    }
    const float Edge = SUI::Scaled(EdgeWidth);
    for (int32 Index = View.Items.Num() - 1; Index >= 0; --Index)
    {
        const FTimelineItem& Item = View.Items[Index];
        const float Top = Layout.Ruler + Layout.Row * static_cast<float>(Item.Track);
        const float X = Layout.Left + (Item.Start - State.Left) * Layout.Scale;
        const float Right = X + Item.Length * Layout.Scale;
        const float Reach = Item.Length > 0.0f ? Edge : SUI::Scaled(MarkSize + 1.0f);
        if (Mouse.Y < Top || Mouse.Y >= Top + Layout.Row || Mouse.X < X - Reach || Mouse.X > Right + Reach)
        {
            continue;
        }

        // The ends of a range that is wide enough to have a middle
        const float Inner = FMath::Min(Edge, (Right - X) * 0.25f);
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

void STimeline::Hold(const SUICanvas& Canvas, const FTimelineView& View, FTimelineState& State, const FLayout& Layout, const FTimelineSpot& Spot, ETimelinePart Part, FTimelineEvents& Events)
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
    State.bMoving |= FMath::Abs(By) * Layout.Scale > SUI::Scaled(DragStart) || Spot.Track != State.HeldAt.Track;
    if (State.IsChanging())
    {
        Events.Changed = FTimelines::Drag(View, State.From, State.Held, By, Spot.Track - State.HeldAt.Track, SUI::IsAltDown());
    }
}
