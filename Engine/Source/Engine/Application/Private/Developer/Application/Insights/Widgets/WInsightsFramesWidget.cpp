#include "Application/Insights/Widgets/WInsightsFramesWidget.h"

#include "Application/Insights/Libraries/LInsightsLibrary.h"
#include "Application/Insights/Libraries/LInsightsStatsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

void WInsightsFramesWidget::Draw(FInsightsData& Data, float Width, float Height)
{
    LUILibrary::BeginRegion("Center", FVector2(Width, Height));
    const FTraceFrame* const Frame = LInsightsLibrary::GetSelectedFrame(Data);
    if (Frame == nullptr)
    {
        LUILibrary::Text("No frames yet.", EUITone::Faint);
        LUILibrary::EndRegion();
        return;
    }
    DrawFrameGraph(Data, LMathLibrary::Clamp(Height * 0.2f, LUILibrary::Scaled(40.0f), LUILibrary::Scaled(96.0f)));

    // The timeline takes what it needs, leaving room for the tabs
    float Needed = LUILibrary::Scaled(RulerHeight);
    for (const FInsightsLane& Lane : LInsightsStatsLibrary::GetLanes(*Frame))
    {
        Needed += GetLaneHeight(Lane);
    }
    const float Room = LUILibrary::GetAvailableSize().Y;
    LUILibrary::BeginRegion("Timeline", FVector2(0.0f, LMathLibrary::Max(LMathLibrary::Min(Needed, Room - LUILibrary::Scaled(190.0f)), LUILibrary::Scaled(48.0f))));
    DrawTimeline(Data, *Frame);
    LUILibrary::EndRegion();

    if (LUILibrary::BeginTabs("InsightsTabs"))
    {
        if (LUILibrary::BeginTab("Timers"))
        {
            DrawTimers(Data);
            LUILibrary::EndTab();
        }
        if (LUILibrary::BeginTab("Counters"))
        {
            DrawCounters(Data);
            LUILibrary::EndTab();
        }
        if (LUILibrary::BeginTab("Log"))
        {
            DrawLog(Data);
            LUILibrary::EndTab();
        }
        LUILibrary::EndTabs();
    }
    LUILibrary::EndRegion();
}

void WInsightsFramesWidget::DrawFrameGraph(FInsightsData& Data, float GraphHeight)
{
    const TArrayView<const FTraceFrame> Frames = LInsightsLibrary::GetFrames(Data);
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const int32 Selected = LInsightsLibrary::GetSelectedPlace(Data);

    DrawFrameHeader(Frames.Num());

    const WUICanvasWidget Canvas("FrameGraph", FVector2(LUILibrary::GetAvailableSize().X, GraphHeight));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Field);
    const float BarsHeight = Size.Y - LUILibrary::Scaled(6.0f);
    const float BarWidth = Size.X / static_cast<float>(LMathLibrary::Max(Frames.Num(), 60));
    const float FirstX = Size.X - BarWidth * static_cast<float>(Frames.Num());
    for (int32 Place = 0; Place < Frames.Num(); ++Place)
    {
        const double Milliseconds = Frames[Place].GetMilliseconds();
        const float Height = static_cast<float>(LMathLibrary::Min(Milliseconds / LInsightsStatsLibrary::GraphTopMilliseconds, 1.0)) * BarsHeight;
        const float X = FirstX + BarWidth * static_cast<float>(Place);
        const FColor Color = Place == Selected ? Colors.Accent : GetSpeedColor(LInsightsStatsLibrary::GetFrameSpeed(Milliseconds));
        Canvas.FillRect(FVector2(X, Size.Y - Height), FVector2(X + LMathLibrary::Max(BarWidth * 0.8f, 1.0f), Size.Y), Color);
    }

    // Dashed budget lines for 60 and 120 frames per second, labelled on the right
    struct FBudget
    {
        double Milliseconds;
        FStringView Label;
        FColor Color;
    };
    const FBudget Budgets[] = {{LInsightsStatsLibrary::Budget60Milliseconds, "16.7 ms \xC2\xB7 60 fps", Colors.Error}, {LInsightsStatsLibrary::Budget120Milliseconds, "8.3 ms \xC2\xB7 120 fps", Colors.Warning}};
    {
        const MUIFontScope Small(EUIFont::MonoSmall);
        for (const FBudget& Budget : Budgets)
        {
            const float Y = Size.Y - static_cast<float>(Budget.Milliseconds / LInsightsStatsLibrary::GraphTopMilliseconds) * BarsHeight;
            Canvas.DashedLine(FVector2(0.0f, Y), FVector2(Size.X, Y), Budget.Color.WithAlpha(120), LUILibrary::Scaled(4.0f), LUILibrary::Scaled(3.0f));
            const float LabelWidth = LUILibrary::MeasureText(Budget.Label, EUIFont::MonoSmall);
            Canvas.Text(FVector2(Size.X - LabelWidth - LUILibrary::Scaled(6.0f), Y - LUILibrary::GetLineHeight(EUIFont::MonoSmall)),
                Budget.Label, Budget.Color);
        }
    }

    if (Canvas.IsHovered() && !Frames.IsEmpty())
    {
        const int32 Place = LMathLibrary::Clamp(static_cast<int32>((Canvas.GetMousePosition().X - FirstX) / BarWidth), 0, Frames.Num() - 1);
        LUILibrary::Tooltip(FString::Format("Frame {} \xC2\xB7 {:.2f} ms", Frames[Place].Index, Frames[Place].GetMilliseconds()));
        if (Canvas.WasClicked())
        {
            LInsightsLibrary::SelectFrame(Data, Frames[Place].Index);
        }
    }
}

void WInsightsFramesWidget::DrawFrameHeader(int32 FrameCount)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Header("FrameHeader", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(24.0f)));
    const FVector2 Size = Header.GetSize();
    Header.FillRect(FVector2::Zero(), Size, Colors.PanelHeader);
    const float TextTop = (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f;
    float X = LUILibrary::Scaled(10.0f);
    {
        const MUIFontScope Strong(EUIFont::Strong);
        Header.Text(FVector2(X, TextTop), "Frames", Colors.Text);
        X += LUILibrary::MeasureText("Frames", EUIFont::Strong) + LUILibrary::Scaled(10.0f);
    }
    const FString Count = FString::Format("{} frames \xC2\xB7 click a bar", FrameCount);
    Header.Text(FVector2(X, TextTop), Count, Colors.TextFaint);
    X += LUILibrary::MeasureText(Count) + LUILibrary::Scaled(10.0f);

    struct FLegend
    {
        EFrameSpeed Speed;
        FStringView Label;
    };
    const FLegend Legend[] = {{EFrameSpeed::Fast, "under 8.3 ms"}, {EFrameSpeed::OverBudget, "over budget"}, {EFrameSpeed::Hitch, "hitch over 16.7 ms"}};
    float Right = Size.X - LUILibrary::Scaled(10.0f);
    for (int32 Index = 2; Index >= 0; --Index)
    {
        const float LabelWidth = LUILibrary::MeasureText(Legend[Index].Label);
        if (Right - LabelWidth - LUILibrary::Scaled(12.0f) < X)
        {
            break;
        }
        Header.Text(FVector2(Right - LabelWidth, TextTop), Legend[Index].Label, Colors.TextFaint);
        const float Swatch = LUILibrary::Scaled(8.0f);
        const float SwatchLeft = Right - LabelWidth - LUILibrary::Scaled(4.0f) - Swatch;
        Header.FillRect(FVector2(SwatchLeft, (Size.Y - Swatch) * 0.5f),
            FVector2(SwatchLeft + Swatch, (Size.Y + Swatch) * 0.5f), GetSpeedColor(Legend[Index].Speed));
        Right = SwatchLeft - LUILibrary::Scaled(10.0f);
    }
}

void WInsightsFramesWidget::DrawTimeline(FInsightsData& Data, const FTraceFrame& Frame)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float LabelWidth = LUILibrary::Scaled(LabelColumnWidth);
    const FInsightsWindow Window = LInsightsLibrary::GetWindow(Data, Frame);

    // One track per thread, one row per depth
    const TArray<FInsightsLane> Lanes = LInsightsStatsLibrary::GetLanes(Frame);
    TArray<float> LaneTop;
    float ContentHeight = LUILibrary::Scaled(RulerHeight);
    for (const FInsightsLane& Lane : Lanes)
    {
        LaneTop.Add(ContentHeight);
        ContentHeight += GetLaneHeight(Lane);
    }

    // The tracks: a label column with the thread's name, then its zones
    const WUICanvasWidget Canvas("TimelineCanvas", FVector2(LUILibrary::GetAvailableSize().X, ContentHeight));
    const FVector2 Size = Canvas.GetSize();
    for (int32 LaneIndex = 0; LaneIndex < Lanes.Num(); ++LaneIndex)
    {
        const int32 Thread = Lanes[LaneIndex].Thread;
        const float Top = LaneTop[LaneIndex];
        const float Bottom = LaneIndex + 1 < Lanes.Num() ? LaneTop[LaneIndex + 1] : Size.Y;
        Canvas.FillRect(FVector2(0.0f, Top), FVector2(Size.X, Bottom), LaneIndex % 2 == 0 ? Colors.Panel : Colors.RowAlt);
        Canvas.Line(FVector2(LabelWidth - 0.5f, Top), FVector2(LabelWidth - 0.5f, Bottom), Colors.LineSoft);
        {
            const MUIFontScope Strong(EUIFont::Strong);
            Canvas.Text(FVector2(LUILibrary::Scaled(10.0f), Top + LUILibrary::Scaled(5.0f)), LInsightsStatsLibrary::GetThreadName(Thread), Colors.Text);
        }
        const MUIFontScope Small(EUIFont::Small);
        Canvas.Text(FVector2(LUILibrary::Scaled(10.0f), Top + LUILibrary::Scaled(5.0f) + LUILibrary::GetLineHeight(EUIFont::Strong)),
            LInsightsStatsLibrary::GetThreadRole(Thread), Colors.TextFaint);
    }
    const int32 Hovered = DrawZones(Canvas, Data, Frame, Window, Lanes, LaneTop);
    DrawRuler(Canvas, Frame, Window);

    if (Hovered != IndexNone)
    {
        const FTraceZone& Zone = Frame.Zones[Hovered];
        LUILibrary::Tooltip(FString::Format("{} \xC2\xB7 {}", Zone.Name, LInsightsStatsLibrary::FormatMilliseconds(Zone.GetMilliseconds())));
    }
    if (Canvas.WasClicked())
    {
        LInsightsLibrary::SelectZone(Data, Hovered);
    }
    const FVector2 Mouse = Canvas.GetMousePosition();
    if (Canvas.IsHovered() && LUILibrary::IsCtrlDown() && Canvas.GetWheel() != 0.0f && Mouse.X > LabelWidth)
    {
        const double Around = Window.Start + static_cast<double>((Mouse.X - LabelWidth) / (Size.X - LabelWidth)) * (Window.End - Window.Start);
        LInsightsLibrary::Zoom(Data, Canvas.GetWheel() > 0.0f ? 1.25 : 0.8, Around);
    }
}

int32 WInsightsFramesWidget::DrawZones(const WUICanvasWidget& Canvas, const FInsightsData& Data, const FTraceFrame& Frame, const FInsightsWindow& Window, const TArray<FInsightsLane>& Lanes, const TArray<float>& LaneTop)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float LabelWidth = LUILibrary::Scaled(LabelColumnWidth);
    const float ZoneHeight = LUILibrary::Scaled(ZoneBarHeight);
    const auto ToX = [&Canvas, &Frame, &Window](uint64 Nanoseconds)
    {
        return GetTimelineX(Canvas, Window, static_cast<double>(Nanoseconds - Frame.StartNanoseconds) / 1.0e6);
    };

    const MUIFontScope Small(EUIFont::Small);
    int32 Hovered = IndexNone;
    for (int32 Index = 0; Index < Frame.Zones.Num(); ++Index)
    {
        const FTraceZone& Zone = Frame.Zones[Index];
        const float X0 = LMathLibrary::Max(ToX(Zone.StartNanoseconds), LabelWidth);
        const float X1 = LMathLibrary::Min(ToX(Zone.EndNanoseconds), Size.X);
        if (X1 < LabelWidth || X0 > Size.X)
        {
            continue;
        }
        const int32 LaneIndex = Lanes.IndexOfByPredicate([&Zone](const FInsightsLane& Lane)
        {
            return Lane.Thread == Zone.Thread;
        });
        const float Y0 = LaneTop[LaneIndex] + LUILibrary::Scaled(4.0f) + static_cast<float>(Zone.Depth) * LUILibrary::Scaled(RowHeight);
        const FVector2 Min = FVector2(X0, Y0);
        const FVector2 Max = FVector2(LMathLibrary::Max(X1, X0 + 1.0f), Y0 + ZoneHeight);

        const FStringView Name(Zone.Name);
        const bool bDimmed = !Data.HighlightedTimer.IsEmpty() && Name != Data.HighlightedTimer;
        Canvas.FillRect(Min, Max, bDimmed ? LInsightsStatsLibrary::GetZoneColor(LUILibrary::GetStyle(), Name).WithAlpha(80) : LInsightsStatsLibrary::GetZoneColor(LUILibrary::GetStyle(), Name), LUILibrary::Scaled(2.0f));
        if (Index == Data.SelectedZone)
        {
            Canvas.StrokeRect(Min, Max, Colors.Accent, LUILibrary::Scaled(1.5f), LUILibrary::Scaled(2.0f));
        }

        // The name and the time when they fit; otherwise the name, cut where the bar ends
        const float Room = Max.X - Min.X - LUILibrary::Scaled(8.0f);
        if (Room >= LUILibrary::Scaled(6.0f))
        {
            const FString Label = FString::Format("{}  {}", Name, LInsightsStatsLibrary::FormatMilliseconds(Zone.GetMilliseconds()));
            const FVector2 TextPosition = FVector2(Min.X + LUILibrary::Scaled(4.0f), Min.Y + (ZoneHeight - LUILibrary::GetLineHeight(EUIFont::Small)) * 0.5f);
            Canvas.TextInBox(TextPosition, FVector2(Max.X - LUILibrary::Scaled(4.0f), Max.Y),
                LUILibrary::MeasureText(Label, EUIFont::Small) <= Room ? FStringView(Label) : Name, Colors.Text);
        }
        if (Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.X <= Max.X && Mouse.Y >= Min.Y && Mouse.Y <= Max.Y)
        {
            Hovered = Index;
        }
    }
    return Hovered;
}

void WInsightsFramesWidget::DrawRuler(const WUICanvasWidget& Canvas, const FTraceFrame& Frame, const FInsightsWindow& Window)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Width = Canvas.GetSize().X;
    const float Height = LUILibrary::Scaled(RulerHeight);
    const float LabelWidth = LUILibrary::Scaled(LabelColumnWidth);
    Canvas.FillRect(FVector2::Zero(), FVector2(Width, Height), Colors.PanelHeader);
    Canvas.Line(FVector2(0.0f, Height - 0.5f), FVector2(Width, Height - 0.5f), Colors.LineSoft);
    {
        const MUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(LUILibrary::Scaled(10.0f), (Height - LUILibrary::GetLineHeight(EUIFont::Strong)) * 0.5f),
            FString::Format("Frame {}", Frame.Index), Colors.Text);
    }
    const MUIFontScope Small(EUIFont::MonoSmall);
    const double Step = GetTickStep(LMathLibrary::Max(Window.End - Window.Start, 0.000001));
    for (double Tick = LMathLibrary::Ceil(Window.Start / Step) * Step; Tick < Window.End; Tick += Step)
    {
        const float X = GetTimelineX(Canvas, Window, Tick);
        if (X < LabelWidth + 1.0f)
        {
            continue;
        }
        Canvas.Line(FVector2(X, LUILibrary::Scaled(4.0f)), FVector2(X, Height - LUILibrary::Scaled(4.0f)), Colors.Line);
        Canvas.Text(FVector2(X + LUILibrary::Scaled(3.0f), LUILibrary::Scaled(4.0f)), LInsightsStatsLibrary::FormatMilliseconds(Tick), Colors.TextFaint);
    }
}

double WInsightsFramesWidget::GetTickStep(double Span)
{
    const double Rough = Span / 8.0;
    const double Power = LMathLibrary::Pow(10.0, LMathLibrary::Floor(LMathLibrary::Log10(Rough)));
    const double Mantissa = Rough / Power;
    return (Mantissa < 1.5 ? 1.0 : (Mantissa < 3.5 ? 2.0 : (Mantissa < 7.5 ? 5.0 : 10.0))) * Power;
}

float WInsightsFramesWidget::GetTimelineX(const WUICanvasWidget& Canvas, const FInsightsWindow& Window, double Milliseconds)
{
    const float LabelWidth = LUILibrary::Scaled(LabelColumnWidth);
    const double Span = LMathLibrary::Max(Window.End - Window.Start, 0.000001);
    return LabelWidth + static_cast<float>((Milliseconds - Window.Start) / Span) * (Canvas.GetSize().X - LabelWidth);
}

float WInsightsFramesWidget::GetLaneHeight(const FInsightsLane& Lane)
{
    return LMathLibrary::Max(static_cast<float>(Lane.Rows) * LUILibrary::Scaled(RowHeight) + LUILibrary::Scaled(8.0f), LUILibrary::Scaled(40.0f));
}

void WInsightsFramesWidget::DrawTimers(FInsightsData& Data)
{
    static constexpr FStringView Ranges[] = {"This frame", "40 frames"};
    static constexpr FStringView RangeTips[] = {"This frame\nCounts the timers of the selected frame only.",
        "40 frames\nAdds up the timers over the 40 frames around the selected one."};
    int32 Range = Data.bTimersOverFrames ? 1 : 0;
    if (LUILibrary::Segmented("TimerRange", Ranges, Range, RangeTips))
    {
        LInsightsLibrary::SetTimersOverFrames(Data, Range == 1);
    }
    LUILibrary::SameLine();
    LUILibrary::TextInFont("Click a timer to pick out its zones in the timeline.", EUIFont::Small, EUITone::Faint);

    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Timer"), FUIColumn::Fixed("Count", 70.0f), FUIColumn::Fixed("Inclusive", 90.0f),
        FUIColumn::Fixed("Exclusive", 90.0f), FUIColumn::Fixed("Average", 80.0f), FUIColumn::Fixed("Max", 80.0f)};
    if (!LUILibrary::BeginTable("Timers", Columns))
    {
        return;
    }

    // Numbers line up on the right, in the monospace font
    const auto Number = [](FStringView Text, EUITone Tone)
    {
        LUILibrary::AlignRight(LUILibrary::MeasureText(Text, EUIFont::Mono));
        LUILibrary::TextMono(Text, Tone);
    };
    for (const FTraceTimer& Timer : LInsightsStatsLibrary::GetTimers(Data))
    {
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (!LUILibrary::IsRowVisible())
        {
            continue;
        }
        if (LUILibrary::SelectableRow(Timer.Name, Timer.Name == Data.HighlightedTimer))
        {
            LInsightsLibrary::HighlightTimer(Data, Timer.Name);
        }
        LUILibrary::Tooltip(FString::Format("{}\nPicks out this timer's zones in the timeline.", Timer.Name));
        LUILibrary::Swatch(LInsightsStatsLibrary::GetZoneColor(LUILibrary::GetStyle(), Timer.Name));
        LUILibrary::SameLine(6.0f);
        LUILibrary::Text(Timer.Name);
        LUILibrary::TableColumn();
        Number(FString::Format("{}", Timer.Count), EUITone::Muted);
        LUILibrary::TableColumn();
        Number(LInsightsStatsLibrary::FormatMilliseconds(Timer.InclusiveMilliseconds), EUITone::Normal);
        LUILibrary::TableColumn();
        Number(LInsightsStatsLibrary::FormatMilliseconds(Timer.ExclusiveMilliseconds), EUITone::Muted);
        LUILibrary::TableColumn();
        Number(LInsightsStatsLibrary::FormatMilliseconds(Timer.InclusiveMilliseconds / static_cast<double>(LMathLibrary::Max(Timer.Count, 1))), EUITone::Muted);
        LUILibrary::TableColumn();
        Number(LInsightsStatsLibrary::FormatMilliseconds(Timer.MaxMilliseconds), Timer.MaxMilliseconds > LInsightsStatsLibrary::LongZoneMilliseconds ? EUITone::Error : EUITone::Muted);
    }
    LUILibrary::EndTable();
}

void WInsightsFramesWidget::DrawCounters(FInsightsData& Data)
{
    const TArray<FInsightsCounter> Counters = LInsightsStatsLibrary::GetCounters(Data);
    if (Counters.IsEmpty())
    {
        LUILibrary::Text("No counters in these frames. ENGINE_TRACE_COUNTER records one while the Counters channel is on.", EUITone::Faint);
        return;
    }
    LUILibrary::BeginRegion("Counters", FVector2(0.0f, 0.0f));
    for (int32 Index = 0; Index < Counters.Num(); ++Index)
    {
        DrawCounterRow(Data, Counters[Index], Index);
    }
    LUILibrary::EndRegion();
}

void WInsightsFramesWidget::DrawCounterRow(FInsightsData& Data, const FInsightsCounter& Counter, int32 Index)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const TArrayView<const FTraceFrame> Frames = LInsightsLibrary::GetFrames(Data);
    const int32 Selected = LInsightsLibrary::GetSelectedPlace(Data);
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FColor Lines[] = {LUIStylesLibrary::GetHueColor(Style, EUIHue::Blue), LUIStylesLibrary::GetHueColor(Style, EUIHue::Mint),
        LUIStylesLibrary::GetHueColor(Style, EUIHue::Violet), LUIStylesLibrary::GetHueColor(Style, EUIHue::Amber)};
    const WUICanvasWidget Row(FString::Format("Counter.{}", Index), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(44.0f)));
    const FVector2 Size = Row.GetSize();
    const float GraphLeft = LUILibrary::Scaled(180.0f);
    const float GraphWidth = LMathLibrary::Max(Size.X - GraphLeft - LUILibrary::Scaled(8.0f), 1.0f);
    Row.FillRect(FVector2::Zero(), Size, Index % 2 == 0 ? Colors.Panel : Colors.RowAlt);
    Row.Text(FVector2(LUILibrary::Scaled(10.0f), LUILibrary::Scaled(6.0f)), Counter.Name, Colors.Text);
    const TOptional<double> Value = Counter.Values.IsValidIndex(Selected) ? Counter.Values[Selected] : TOptional<double>();
    {
        const MUIFontScope Mono(EUIFont::MonoSmall);
        Row.Text(FVector2(LUILibrary::Scaled(10.0f), LUILibrary::Scaled(24.0f)),
            Value.IsSet() ? FString::Format("{:g}", Value.GetValue()) : FString("\xE2\x80\x94"), Colors.TextFaint);
    }

    // The values as a line over every shown frame, with the selected frame marked
    const auto ToPoint = [&Counter, GraphLeft, GraphWidth, &Size](int32 Place, double Number)
    {
        const float X = GraphLeft + GraphWidth * static_cast<float>(Place) / static_cast<float>(LMathLibrary::Max(Counter.Values.Num() - 1, 1));
        const float Y = Size.Y - LUILibrary::Scaled(4.0f) - static_cast<float>(Number / LMathLibrary::Max(Counter.Max, 1.0e-9)) * (Size.Y - LUILibrary::Scaled(8.0f));
        return FVector2(X, Y);
    };
    TOptional<FVector2> Previous;
    for (int32 Place = 0; Place < Counter.Values.Num(); ++Place)
    {
        if (!Counter.Values[Place].IsSet())
        {
            Previous.Reset();
            continue;
        }
        const FVector2 Point = ToPoint(Place, Counter.Values[Place].GetValue());
        if (Previous.IsSet())
        {
            Row.Line(Previous.GetValue(), Point, Lines[Index % 4], LUILibrary::Scaled(1.5f));
        }
        Previous = Point;
    }
    const float MarkX = ToPoint(LMathLibrary::Max(Selected, 0), 0.0).X;
    Row.Line(FVector2(MarkX, 0.0f), FVector2(MarkX, Size.Y), Colors.Text.WithAlpha(160));

    const FVector2 Mouse = Row.GetMousePosition();
    if (Row.IsHovered() && Mouse.X >= GraphLeft && !Frames.IsEmpty())
    {
        const int32 Place = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Round((Mouse.X - GraphLeft) / GraphWidth * static_cast<float>(LMathLibrary::Max(Frames.Num() - 1, 1)))), 0, Frames.Num() - 1);
        const TOptional<double> Hovered = Counter.Values.IsValidIndex(Place) ? Counter.Values[Place] : TOptional<double>();
        LUILibrary::Tooltip(FString::Format("Frame {} \xC2\xB7 {}", Frames[Place].Index, Hovered.IsSet() ? FString::Format("{:g}", Hovered.GetValue()) : FString("not recorded")));
        if (Row.WasClicked())
        {
            LInsightsLibrary::SelectFrame(Data, Frames[Place].Index);
        }
    }
}

void WInsightsFramesWidget::DrawLog(FInsightsData& Data)
{
    const TArray<FInsightsLogLine> Lines = LInsightsStatsLibrary::GetLogLines(Data);
    if (Lines.IsEmpty())
    {
        LUILibrary::Text("No log lines in these frames. The Log channel records them while it is on.", EUITone::Faint);
        return;
    }
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Frame", 80.0f), FUIColumn::Fixed("Category", 120.0f), FUIColumn::Stretched("Message")};
    if (!LUILibrary::BeginTable("Log", Columns))
    {
        return;
    }
    const FTraceFrame* const Selected = LInsightsLibrary::GetSelectedFrame(Data);
    for (int32 Index = 0; Index < Lines.Num(); ++Index)
    {
        const FInsightsLogLine& Line = Lines[Index];
        LUILibrary::TableRow();
        LUILibrary::TableColumn();

        // A message of more than one line makes its row higher, so it is drawn out of view too
        if (!LUILibrary::IsRowVisible() && !Line.Message->Text.Contains("\n"))
        {
            continue;
        }
        const EUITone Tone = Line.Message->Level == ELogLevel::Error ? EUITone::Error : (Line.Message->Level == ELogLevel::Warning ? EUITone::Warning : EUITone::Normal);
        if (LUILibrary::SelectableRow(FString::Format("Log.{}", Index), Selected != nullptr && Selected->Index == Line.Frame))
        {
            LInsightsLibrary::SelectFrame(Data, Line.Frame);
        }
        LUILibrary::Tooltip(FString::Format("Frame {}\nSelects the frame this line was written in.", Line.Frame));
        LUILibrary::TextMono(FString::Format("F{}", Line.Frame), EUITone::Faint);
        LUILibrary::TableColumn();
        LUILibrary::TextMono(Line.Message->Category, Tone == EUITone::Normal ? EUITone::Muted : Tone);
        LUILibrary::TableColumn();
        LUILibrary::TextMono(Line.Message->Text, Tone);
    }
    LUILibrary::EndTable();
}

FColor WInsightsFramesWidget::GetSpeedColor(EFrameSpeed Speed)
{
    // Fast frames stay quiet beside the frames that need a look
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    switch (Speed)
    {
    case EFrameSpeed::Fast:       return FColor::Lerp(Colors.Base, Colors.Ok, 0.55f);
    case EFrameSpeed::OverBudget: return FColor::Lerp(Colors.Base, Colors.Warning, 0.8f);
    case EFrameSpeed::Hitch:      return FColor::Lerp(Colors.Base, Colors.Error, 0.8f);
    }
    return FColor::Lerp(Colors.Base, Colors.Ok, 0.55f);
}
