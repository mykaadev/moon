#include "Insights/UI/SInsightsFrames.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Insights/Library/FInsights.h"
    #include "Insights/Library/FInsightsStats.h"
    #include "UI/Library/FUIStyles.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"

void SInsightsFrames::Draw(FInsightsData& Data, float Width, float Height)
{
    SUI::BeginRegion("Center", FVector2(Width, Height));
    const FTraceFrame* const Frame = FInsights::GetSelectedFrame(Data);
    if (Frame == nullptr)
    {
        SUI::Text("No frames yet.", EUITone::Faint);
        SUI::EndRegion();
        return;
    }
    DrawFrameGraph(Data, FMath::Clamp(Height * 0.2f, SUI::Scaled(40.0f), SUI::Scaled(96.0f)));

    // The timeline takes what it needs, leaving room for the tabs
    float Needed = SUI::Scaled(RulerHeight);
    for (const FInsightsLane& Lane : FInsightsStats::GetLanes(*Frame))
    {
        Needed += GetLaneHeight(Lane);
    }
    const float Room = SUI::GetAvailableSize().Y;
    SUI::BeginRegion("Timeline", FVector2(0.0f, FMath::Max(FMath::Min(Needed, Room - SUI::Scaled(190.0f)), SUI::Scaled(48.0f))));
    DrawTimeline(Data, *Frame);
    SUI::EndRegion();

    if (SUI::BeginTabs("InsightsTabs"))
    {
        if (SUI::BeginTab("Timers"))
        {
            DrawTimers(Data);
            SUI::EndTab();
        }
        if (SUI::BeginTab("Counters"))
        {
            DrawCounters(Data);
            SUI::EndTab();
        }
        if (SUI::BeginTab("Log"))
        {
            DrawLog(Data);
            SUI::EndTab();
        }
        SUI::EndTabs();
    }
    SUI::EndRegion();
}

void SInsightsFrames::DrawFrameGraph(FInsightsData& Data, float GraphHeight)
{
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const int32 Selected = FInsights::GetSelectedPlace(Data);

    DrawFrameHeader(Frames.Num());

    const SUICanvas Canvas("FrameGraph", FVector2(SUI::GetAvailableSize().X, GraphHeight));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Field);
    const float BarsHeight = Size.Y - SUI::Scaled(6.0f);
    const float BarWidth = Size.X / static_cast<float>(FMath::Max(Frames.Num(), 60));
    const float FirstX = Size.X - BarWidth * static_cast<float>(Frames.Num());
    for (int32 Place = 0; Place < Frames.Num(); ++Place)
    {
        const double Milliseconds = Frames[Place].GetMilliseconds();
        const float Height = static_cast<float>(FMath::Min(Milliseconds / FInsightsStats::GraphTopMilliseconds, 1.0)) * BarsHeight;
        const float X = FirstX + BarWidth * static_cast<float>(Place);
        const FColor Color = Place == Selected ? Colors.Accent : GetSpeedColor(FInsightsStats::GetFrameSpeed(Milliseconds));
        Canvas.FillRect(FVector2(X, Size.Y - Height), FVector2(X + FMath::Max(BarWidth * 0.8f, 1.0f), Size.Y), Color);
    }

    // Dashed budget lines for 60 and 120 frames per second, labelled on the right
    struct FBudget
    {
        double Milliseconds;
        FStringView Label;
        FColor Color;
    };
    const FBudget Budgets[] = {{FInsightsStats::Budget60Milliseconds, "16.7 ms \xC2\xB7 60 fps", Colors.Error}, {FInsightsStats::Budget120Milliseconds, "8.3 ms \xC2\xB7 120 fps", Colors.Warning}};
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        for (const FBudget& Budget : Budgets)
        {
            const float Y = Size.Y - static_cast<float>(Budget.Milliseconds / FInsightsStats::GraphTopMilliseconds) * BarsHeight;
            Canvas.DashedLine(FVector2(0.0f, Y), FVector2(Size.X, Y), Budget.Color.WithAlpha(120), SUI::Scaled(4.0f), SUI::Scaled(3.0f));
            const float LabelWidth = SUI::MeasureText(Budget.Label, EUIFont::MonoSmall);
            Canvas.Text(FVector2(Size.X - LabelWidth - SUI::Scaled(6.0f), Y - SUI::GetLineHeight(EUIFont::MonoSmall)),
                Budget.Label, Budget.Color);
        }
    }

    if (Canvas.IsHovered() && !Frames.IsEmpty())
    {
        const int32 Place = FMath::Clamp(static_cast<int32>((Canvas.GetMousePosition().X - FirstX) / BarWidth), 0, Frames.Num() - 1);
        SUI::Tooltip(FString::Format("Frame {} \xC2\xB7 {:.2f} ms", Frames[Place].Index, Frames[Place].GetMilliseconds()));
        if (Canvas.WasClicked())
        {
            FInsights::SelectFrame(Data, Frames[Place].Index);
        }
    }
}

void SInsightsFrames::DrawFrameHeader(int32 FrameCount)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Header("FrameHeader", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(24.0f)));
    const FVector2 Size = Header.GetSize();
    Header.FillRect(FVector2::Zero(), Size, Colors.PanelHeader);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    float X = SUI::Scaled(10.0f);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Header.Text(FVector2(X, TextTop), "Frames", Colors.Text);
        X += SUI::MeasureText("Frames", EUIFont::Strong) + SUI::Scaled(10.0f);
    }
    const FString Count = FString::Format("{} frames \xC2\xB7 click a bar", FrameCount);
    Header.Text(FVector2(X, TextTop), Count, Colors.TextFaint);
    X += SUI::MeasureText(Count) + SUI::Scaled(10.0f);

    struct FLegend
    {
        EFrameSpeed Speed;
        FStringView Label;
    };
    const FLegend Legend[] = {{EFrameSpeed::Fast, "under 8.3 ms"}, {EFrameSpeed::OverBudget, "over budget"}, {EFrameSpeed::Hitch, "hitch over 16.7 ms"}};
    float Right = Size.X - SUI::Scaled(10.0f);
    for (int32 Index = 2; Index >= 0; --Index)
    {
        const float LabelWidth = SUI::MeasureText(Legend[Index].Label);
        if (Right - LabelWidth - SUI::Scaled(12.0f) < X)
        {
            break;
        }
        Header.Text(FVector2(Right - LabelWidth, TextTop), Legend[Index].Label, Colors.TextFaint);
        const float Swatch = SUI::Scaled(8.0f);
        const float SwatchLeft = Right - LabelWidth - SUI::Scaled(4.0f) - Swatch;
        Header.FillRect(FVector2(SwatchLeft, (Size.Y - Swatch) * 0.5f),
            FVector2(SwatchLeft + Swatch, (Size.Y + Swatch) * 0.5f), GetSpeedColor(Legend[Index].Speed));
        Right = SwatchLeft - SUI::Scaled(10.0f);
    }
}

void SInsightsFrames::DrawTimeline(FInsightsData& Data, const FTraceFrame& Frame)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float LabelWidth = SUI::Scaled(LabelColumnWidth);
    const FInsightsWindow Window = FInsights::GetWindow(Data, Frame);

    // One track per thread, one row per depth
    const TArray<FInsightsLane> Lanes = FInsightsStats::GetLanes(Frame);
    TArray<float> LaneTop;
    float ContentHeight = SUI::Scaled(RulerHeight);
    for (const FInsightsLane& Lane : Lanes)
    {
        LaneTop.Add(ContentHeight);
        ContentHeight += GetLaneHeight(Lane);
    }

    // The tracks: a label column with the thread's name, then its zones
    const SUICanvas Canvas("TimelineCanvas", FVector2(SUI::GetAvailableSize().X, ContentHeight));
    const FVector2 Size = Canvas.GetSize();
    for (int32 LaneIndex = 0; LaneIndex < Lanes.Num(); ++LaneIndex)
    {
        const int32 Thread = Lanes[LaneIndex].Thread;
        const float Top = LaneTop[LaneIndex];
        const float Bottom = LaneIndex + 1 < Lanes.Num() ? LaneTop[LaneIndex + 1] : Size.Y;
        Canvas.FillRect(FVector2(0.0f, Top), FVector2(Size.X, Bottom), LaneIndex % 2 == 0 ? Colors.Panel : Colors.RowAlt);
        Canvas.Line(FVector2(LabelWidth - 0.5f, Top), FVector2(LabelWidth - 0.5f, Bottom), Colors.LineSoft);
        {
            const SUIFontScope Strong(EUIFont::Strong);
            Canvas.Text(FVector2(SUI::Scaled(10.0f), Top + SUI::Scaled(5.0f)), FInsightsStats::GetThreadName(Thread), Colors.Text);
        }
        const SUIFontScope Small(EUIFont::Small);
        Canvas.Text(FVector2(SUI::Scaled(10.0f), Top + SUI::Scaled(5.0f) + SUI::GetLineHeight(EUIFont::Strong)),
            FInsightsStats::GetThreadRole(Thread), Colors.TextFaint);
    }
    const int32 Hovered = DrawZones(Canvas, Data, Frame, Window, Lanes, LaneTop);
    DrawRuler(Canvas, Frame, Window);

    if (Hovered != IndexNone)
    {
        const FTraceZone& Zone = Frame.Zones[Hovered];
        SUI::Tooltip(FString::Format("{} \xC2\xB7 {}", Zone.Name, FInsightsStats::FormatMilliseconds(Zone.GetMilliseconds())));
    }
    if (Canvas.WasClicked())
    {
        FInsights::SelectZone(Data, Hovered);
    }
    const FVector2 Mouse = Canvas.GetMousePosition();
    if (Canvas.IsHovered() && SUI::IsCtrlDown() && Canvas.GetWheel() != 0.0f && Mouse.X > LabelWidth)
    {
        const double Around = Window.Start + static_cast<double>((Mouse.X - LabelWidth) / (Size.X - LabelWidth)) * (Window.End - Window.Start);
        FInsights::Zoom(Data, Canvas.GetWheel() > 0.0f ? 1.25 : 0.8, Around);
    }
}

int32 SInsightsFrames::DrawZones(const SUICanvas& Canvas, const FInsightsData& Data, const FTraceFrame& Frame, const FInsightsWindow& Window, const TArray<FInsightsLane>& Lanes, const TArray<float>& LaneTop)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float LabelWidth = SUI::Scaled(LabelColumnWidth);
    const float ZoneHeight = SUI::Scaled(ZoneBarHeight);
    const auto ToX = [&Canvas, &Frame, &Window](uint64 Nanoseconds)
    {
        return GetTimelineX(Canvas, Window, static_cast<double>(Nanoseconds - Frame.StartNanoseconds) / 1.0e6);
    };

    const SUIFontScope Small(EUIFont::Small);
    int32 Hovered = IndexNone;
    for (int32 Index = 0; Index < Frame.Zones.Num(); ++Index)
    {
        const FTraceZone& Zone = Frame.Zones[Index];
        const float X0 = FMath::Max(ToX(Zone.StartNanoseconds), LabelWidth);
        const float X1 = FMath::Min(ToX(Zone.EndNanoseconds), Size.X);
        if (X1 < LabelWidth || X0 > Size.X)
        {
            continue;
        }
        const int32 LaneIndex = Lanes.IndexOfByPredicate([&Zone](const FInsightsLane& Lane)
        {
            return Lane.Thread == Zone.Thread;
        });
        const float Y0 = LaneTop[LaneIndex] + SUI::Scaled(4.0f) + static_cast<float>(Zone.Depth) * SUI::Scaled(RowHeight);
        const FVector2 Min = FVector2(X0, Y0);
        const FVector2 Max = FVector2(FMath::Max(X1, X0 + 1.0f), Y0 + ZoneHeight);

        const FStringView Name(Zone.Name);
        const bool bDimmed = !Data.HighlightedTimer.IsEmpty() && Name != Data.HighlightedTimer;
        Canvas.FillRect(Min, Max, bDimmed ? FInsightsStats::GetZoneColor(SUI::GetStyle(), Name).WithAlpha(80) : FInsightsStats::GetZoneColor(SUI::GetStyle(), Name), SUI::Scaled(2.0f));
        if (Index == Data.SelectedZone)
        {
            Canvas.StrokeRect(Min, Max, Colors.Accent, SUI::Scaled(1.5f), SUI::Scaled(2.0f));
        }

        // The name and the time when they fit; otherwise the name, cut where the bar ends
        const float Room = Max.X - Min.X - SUI::Scaled(8.0f);
        if (Room >= SUI::Scaled(6.0f))
        {
            const FString Label = FString::Format("{}  {}", Name, FInsightsStats::FormatMilliseconds(Zone.GetMilliseconds()));
            const FVector2 TextPosition = FVector2(Min.X + SUI::Scaled(4.0f), Min.Y + (ZoneHeight - SUI::GetLineHeight(EUIFont::Small)) * 0.5f);
            Canvas.TextInBox(TextPosition, FVector2(Max.X - SUI::Scaled(4.0f), Max.Y),
                SUI::MeasureText(Label, EUIFont::Small) <= Room ? FStringView(Label) : Name, Colors.Text);
        }
        if (Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.X <= Max.X && Mouse.Y >= Min.Y && Mouse.Y <= Max.Y)
        {
            Hovered = Index;
        }
    }
    return Hovered;
}

void SInsightsFrames::DrawRuler(const SUICanvas& Canvas, const FTraceFrame& Frame, const FInsightsWindow& Window)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Width = Canvas.GetSize().X;
    const float Height = SUI::Scaled(RulerHeight);
    const float LabelWidth = SUI::Scaled(LabelColumnWidth);
    Canvas.FillRect(FVector2::Zero(), FVector2(Width, Height), Colors.PanelHeader);
    Canvas.Line(FVector2(0.0f, Height - 0.5f), FVector2(Width, Height - 0.5f), Colors.LineSoft);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(SUI::Scaled(10.0f), (Height - SUI::GetLineHeight(EUIFont::Strong)) * 0.5f),
            FString::Format("Frame {}", Frame.Index), Colors.Text);
    }
    const SUIFontScope Small(EUIFont::MonoSmall);
    const double Step = GetTickStep(FMath::Max(Window.End - Window.Start, 0.000001));
    for (double Tick = FMath::Ceil(Window.Start / Step) * Step; Tick < Window.End; Tick += Step)
    {
        const float X = GetTimelineX(Canvas, Window, Tick);
        if (X < LabelWidth + 1.0f)
        {
            continue;
        }
        Canvas.Line(FVector2(X, SUI::Scaled(4.0f)), FVector2(X, Height - SUI::Scaled(4.0f)), Colors.Line);
        Canvas.Text(FVector2(X + SUI::Scaled(3.0f), SUI::Scaled(4.0f)), FInsightsStats::FormatMilliseconds(Tick), Colors.TextFaint);
    }
}

double SInsightsFrames::GetTickStep(double Span)
{
    const double Rough = Span / 8.0;
    const double Power = FMath::Pow(10.0, FMath::Floor(FMath::Log10(Rough)));
    const double Mantissa = Rough / Power;
    return (Mantissa < 1.5 ? 1.0 : (Mantissa < 3.5 ? 2.0 : (Mantissa < 7.5 ? 5.0 : 10.0))) * Power;
}

float SInsightsFrames::GetTimelineX(const SUICanvas& Canvas, const FInsightsWindow& Window, double Milliseconds)
{
    const float LabelWidth = SUI::Scaled(LabelColumnWidth);
    const double Span = FMath::Max(Window.End - Window.Start, 0.000001);
    return LabelWidth + static_cast<float>((Milliseconds - Window.Start) / Span) * (Canvas.GetSize().X - LabelWidth);
}

float SInsightsFrames::GetLaneHeight(const FInsightsLane& Lane)
{
    return FMath::Max(static_cast<float>(Lane.Rows) * SUI::Scaled(RowHeight) + SUI::Scaled(8.0f), SUI::Scaled(40.0f));
}

void SInsightsFrames::DrawTimers(FInsightsData& Data)
{
    static constexpr FStringView Ranges[] = {"This frame", "40 frames"};
    static constexpr FStringView RangeTips[] = {"This frame\nCounts the timers of the selected frame only.",
        "40 frames\nAdds up the timers over the 40 frames around the selected one."};
    int32 Range = Data.bTimersOverFrames ? 1 : 0;
    if (SUI::Segmented("TimerRange", Ranges, Range, RangeTips))
    {
        FInsights::SetTimersOverFrames(Data, Range == 1);
    }
    SUI::SameLine();
    SUI::TextInFont("Click a timer to pick out its zones in the timeline.", EUIFont::Small, EUITone::Faint);

    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Timer"), FUIColumn::Fixed("Count", 70.0f), FUIColumn::Fixed("Inclusive", 90.0f),
        FUIColumn::Fixed("Exclusive", 90.0f), FUIColumn::Fixed("Average", 80.0f), FUIColumn::Fixed("Max", 80.0f)};
    if (!SUI::BeginTable("Timers", Columns))
    {
        return;
    }

    // Numbers line up on the right, in the monospace font
    const auto Number = [](FStringView Text, EUITone Tone)
    {
        SUI::AlignRight(SUI::MeasureText(Text, EUIFont::Mono));
        SUI::TextMono(Text, Tone);
    };
    for (const FTraceTimer& Timer : FInsightsStats::GetTimers(Data))
    {
        SUI::TableRow();
        SUI::TableColumn();
        if (!SUI::IsRowVisible())
        {
            continue;
        }
        if (SUI::SelectableRow(Timer.Name, Timer.Name == Data.HighlightedTimer))
        {
            FInsights::HighlightTimer(Data, Timer.Name);
        }
        SUI::Tooltip(FString::Format("{}\nPicks out this timer's zones in the timeline.", Timer.Name));
        SUI::Swatch(FInsightsStats::GetZoneColor(SUI::GetStyle(), Timer.Name));
        SUI::SameLine(6.0f);
        SUI::Text(Timer.Name);
        SUI::TableColumn();
        Number(FString::Format("{}", Timer.Count), EUITone::Muted);
        SUI::TableColumn();
        Number(FInsightsStats::FormatMilliseconds(Timer.InclusiveMilliseconds), EUITone::Normal);
        SUI::TableColumn();
        Number(FInsightsStats::FormatMilliseconds(Timer.ExclusiveMilliseconds), EUITone::Muted);
        SUI::TableColumn();
        Number(FInsightsStats::FormatMilliseconds(Timer.InclusiveMilliseconds / static_cast<double>(FMath::Max(Timer.Count, 1))), EUITone::Muted);
        SUI::TableColumn();
        Number(FInsightsStats::FormatMilliseconds(Timer.MaxMilliseconds), Timer.MaxMilliseconds > FInsightsStats::LongZoneMilliseconds ? EUITone::Error : EUITone::Muted);
    }
    SUI::EndTable();
}

void SInsightsFrames::DrawCounters(FInsightsData& Data)
{
    const TArray<FInsightsCounter> Counters = FInsightsStats::GetCounters(Data);
    if (Counters.IsEmpty())
    {
        SUI::Text("No counters in these frames. ENGINE_TRACE_COUNTER records one while the Counters channel is on.", EUITone::Faint);
        return;
    }
    SUI::BeginRegion("Counters", FVector2(0.0f, 0.0f));
    for (int32 Index = 0; Index < Counters.Num(); ++Index)
    {
        DrawCounterRow(Data, Counters[Index], Index);
    }
    SUI::EndRegion();
}

void SInsightsFrames::DrawCounterRow(FInsightsData& Data, const FInsightsCounter& Counter, int32 Index)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    const int32 Selected = FInsights::GetSelectedPlace(Data);
    const FUIStyle& Style = SUI::GetStyle();
    const FColor Lines[] = {FUIStyles::GetHueColor(Style, EUIHue::Blue), FUIStyles::GetHueColor(Style, EUIHue::Mint),
        FUIStyles::GetHueColor(Style, EUIHue::Violet), FUIStyles::GetHueColor(Style, EUIHue::Amber)};
    const SUICanvas Row(FString::Format("Counter.{}", Index), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(44.0f)));
    const FVector2 Size = Row.GetSize();
    const float GraphLeft = SUI::Scaled(180.0f);
    const float GraphWidth = FMath::Max(Size.X - GraphLeft - SUI::Scaled(8.0f), 1.0f);
    Row.FillRect(FVector2::Zero(), Size, Index % 2 == 0 ? Colors.Panel : Colors.RowAlt);
    Row.Text(FVector2(SUI::Scaled(10.0f), SUI::Scaled(6.0f)), Counter.Name, Colors.Text);
    const TOptional<double> Value = Counter.Values.IsValidIndex(Selected) ? Counter.Values[Selected] : TOptional<double>();
    {
        const SUIFontScope Mono(EUIFont::MonoSmall);
        Row.Text(FVector2(SUI::Scaled(10.0f), SUI::Scaled(24.0f)),
            Value.IsSet() ? FString::Format("{:g}", Value.GetValue()) : FString("\xE2\x80\x94"), Colors.TextFaint);
    }

    // The values as a line over every shown frame, with the selected frame marked
    const auto ToPoint = [&Counter, GraphLeft, GraphWidth, &Size](int32 Place, double Number)
    {
        const float X = GraphLeft + GraphWidth * static_cast<float>(Place) / static_cast<float>(FMath::Max(Counter.Values.Num() - 1, 1));
        const float Y = Size.Y - SUI::Scaled(4.0f) - static_cast<float>(Number / FMath::Max(Counter.Max, 1.0e-9)) * (Size.Y - SUI::Scaled(8.0f));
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
            Row.Line(Previous.GetValue(), Point, Lines[Index % 4], SUI::Scaled(1.5f));
        }
        Previous = Point;
    }
    const float MarkX = ToPoint(FMath::Max(Selected, 0), 0.0).X;
    Row.Line(FVector2(MarkX, 0.0f), FVector2(MarkX, Size.Y), Colors.Text.WithAlpha(160));

    const FVector2 Mouse = Row.GetMousePosition();
    if (Row.IsHovered() && Mouse.X >= GraphLeft && !Frames.IsEmpty())
    {
        const int32 Place = FMath::Clamp(static_cast<int32>(FMath::Round((Mouse.X - GraphLeft) / GraphWidth * static_cast<float>(FMath::Max(Frames.Num() - 1, 1)))), 0, Frames.Num() - 1);
        const TOptional<double> Hovered = Counter.Values.IsValidIndex(Place) ? Counter.Values[Place] : TOptional<double>();
        SUI::Tooltip(FString::Format("Frame {} \xC2\xB7 {}", Frames[Place].Index, Hovered.IsSet() ? FString::Format("{:g}", Hovered.GetValue()) : FString("not recorded")));
        if (Row.WasClicked())
        {
            FInsights::SelectFrame(Data, Frames[Place].Index);
        }
    }
}

void SInsightsFrames::DrawLog(FInsightsData& Data)
{
    const TArray<FInsightsLogLine> Lines = FInsightsStats::GetLogLines(Data);
    if (Lines.IsEmpty())
    {
        SUI::Text("No log lines in these frames. The Log channel records them while it is on.", EUITone::Faint);
        return;
    }
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Frame", 80.0f), FUIColumn::Fixed("Category", 120.0f), FUIColumn::Stretched("Message")};
    if (!SUI::BeginTable("Log", Columns))
    {
        return;
    }
    const FTraceFrame* const Selected = FInsights::GetSelectedFrame(Data);
    for (int32 Index = 0; Index < Lines.Num(); ++Index)
    {
        const FInsightsLogLine& Line = Lines[Index];
        SUI::TableRow();
        SUI::TableColumn();

        // A message of more than one line makes its row higher, so it is drawn out of view too
        if (!SUI::IsRowVisible() && !Line.Message->Text.Contains("\n"))
        {
            continue;
        }
        const EUITone Tone = Line.Message->Level == ELogLevel::Error ? EUITone::Error : (Line.Message->Level == ELogLevel::Warning ? EUITone::Warning : EUITone::Normal);
        if (SUI::SelectableRow(FString::Format("Log.{}", Index), Selected != nullptr && Selected->Index == Line.Frame))
        {
            FInsights::SelectFrame(Data, Line.Frame);
        }
        SUI::Tooltip(FString::Format("Frame {}\nSelects the frame this line was written in.", Line.Frame));
        SUI::TextMono(FString::Format("F{}", Line.Frame), EUITone::Faint);
        SUI::TableColumn();
        SUI::TextMono(Line.Message->Category, Tone == EUITone::Normal ? EUITone::Muted : Tone);
        SUI::TableColumn();
        SUI::TextMono(Line.Message->Text, Tone);
    }
    SUI::EndTable();
}

FColor SInsightsFrames::GetSpeedColor(EFrameSpeed Speed)
{
    // Fast frames stay quiet beside the frames that need a look
    const FUIColors& Colors = SUI::GetStyle().Colors;
    switch (Speed)
    {
    case EFrameSpeed::Fast:       return FColor::Lerp(Colors.Base, Colors.Ok, 0.55f);
    case EFrameSpeed::OverBudget: return FColor::Lerp(Colors.Base, Colors.Warning, 0.8f);
    case EFrameSpeed::Hitch:      return FColor::Lerp(Colors.Base, Colors.Error, 0.8f);
    }
    return FColor::Lerp(Colors.Base, Colors.Ok, 0.55f);
}

#endif
