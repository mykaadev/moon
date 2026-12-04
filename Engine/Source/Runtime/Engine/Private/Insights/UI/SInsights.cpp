#include "Insights/UI/SInsights.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Insights/Library/FInsights.h"
    #include "UI/MUIContext.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"
    #include <cmath>

static constexpr FLogCategory LogInsights{"Insights"};

SInsights::SInsights(MApplication& InApplication)
    : Application(InApplication)
{
}

SInsights::~SInsights()
{
    ENGINE_CHECKF(!Data.bStarted, "Call Stop before destroying the Insights panel.");
}

void SInsights::Start()
{
    Application.GetUI().GetPanels().Register({
        .Id = FString(PanelId),
        .Title = "Insights",
        .Group = "Debug",
        .Icon = EUIIcon::History,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            DrawPanel();
        },
    });
    RegisterCommands();
    if (const TResult<void> Started = FInsights::Start(Data, Application); Started.IsError())
    {
        FLog::Error(LogInsights, "{}", Started.GetError().Message);
    }
    if (Application.GetCommandLine().GetValue("Trace").IsSet())
    {
        Application.GetUI().FocusPanel(PanelId);
    }
}

void SInsights::Stop()
{
    if (!Data.bStarted)
    {
        return;
    }
    Application.GetUI().GetPanels().Unregister(PanelId);
    for (const FStringView Name : {"trace.save", "trace.open", "trace.export", "trace.live"})
    {
        Application.GetConsole().UnregisterCommand(Name);
    }
    FInsights::Stop(Data, Application);
}

void SInsights::Update()
{
    if (const TOptional<FString> Error = FInsights::Update(Data, Application))
    {
        SUI::Notify(EUINotify::Error, Error.GetValue());
    }
}

void SInsights::RegisterCommands()
{
    MConsole& Target = Application.GetConsole();
    Target.RegisterCommand({
        .Name = "trace.save",
        .Description = "Save the frames Insights shows as an .mtrace file in the traces folder",
        .Run = [this](MConsole& Out, TArrayView<const FString>)
        {
            const TResult<FString> Saved = FInsights::SaveTrace(Data);
            Out.Print(Saved.IsOk() ? FString::Format("Saved {}", Saved.GetValue()) : Saved.GetError().Message, Saved.IsOk() ? EConsoleTone::Success : EConsoleTone::Error);
        },
    });
    Target.RegisterCommand({
        .Name = "trace.open",
        .Arguments = "<file>",
        .Description = "Show a saved trace in Insights: a path, or a name in the traces folder",
        .Run = [this](MConsole& Out, TArrayView<const FString> Arguments)
        {
            if (Arguments.IsEmpty())
            {
                Out.Print("trace.open needs a file, such as Frames-1-600.mtrace", EConsoleTone::Error);
                return;
            }
            const TResult<void> Opened = FInsights::OpenTrace(Data, Arguments[0]);
            Out.Print(Opened.IsOk() ? FString::Format("Showing {}", Arguments[0]) : Opened.GetError().Message, Opened.IsOk() ? EConsoleTone::Success : EConsoleTone::Error);
            Application.GetUI().FocusPanel(PanelId);
        },
    });
    Target.RegisterCommand({
        .Name = "trace.export",
        .Description = "Write the frames Insights shows as a Chrome trace JSON file, for chrome://tracing and Perfetto",
        .Run = [this](MConsole& Out, TArrayView<const FString>)
        {
            const TResult<FString> Exported = FInsights::ExportTrace(Data);
            Out.Print(Exported.IsOk() ? FString::Format("Exported {}", Exported.GetValue()) : Exported.GetError().Message, Exported.IsOk() ? EConsoleTone::Success : EConsoleTone::Error);
        },
    });
    Target.RegisterCommand({
        .Name = "trace.live",
        .Description = "Show this program's trace in Insights again",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            FInsights::ShowLiveTrace(Data);
        },
    });
}

void SInsights::DrawPanel()
{
    FInsights::MarkPanelDrawn(Data);
    DrawToolbar();

    // The sessions on the left, the frames in the middle, the details on the right; a narrow
    // panel drops the sessions, then the details, to keep the frames readable
    const FVector2 Room = SUI::GetAvailableSize();
    const float Spacing = SUI::GetItemSpacing().X;
    const float MinCenter = SUI::Scaled(420.0f);
    float Left = SUI::Scaled(210.0f);
    float Right = SUI::Scaled(280.0f);
    if (Room.X - Left - Right - Spacing * 2.0f < MinCenter)
    {
        Left = 0.0f;
    }
    if (Room.X - Left - Right - Spacing * 2.0f < MinCenter)
    {
        Right = 0.0f;
    }
    if (Left > 0.0f)
    {
        DrawSessions(Left, Room.Y);
        SUI::SameLine();
    }
    DrawCenter(Room.X - Left - Right - (Left > 0.0f ? Spacing : 0.0f) - (Right > 0.0f ? Spacing : 0.0f), Room.Y);
    if (Right > 0.0f)
    {
        SUI::SameLine();
        DrawDetails(Right, Room.Y);
    }
}

void SInsights::DrawToolbar()
{
    SUI::Tag(FInsights::GetShownName(Data, Application), EUITone::Accent);
    SUI::SameLine();
    const bool bCanFollow = FInsights::CanFollow(Data);
    const FStringView Status = !bCanFollow ? FStringView("saved trace") : (!Data.bFollowing ? FStringView("paused") : (Data.bShownLive ? FStringView("live") : FStringView("recording")));
    SUI::TextInFont(Status, EUIFont::MonoSmall, Data.bFollowing ? EUITone::Ok : EUITone::Faint);
    SUI::SameLine(12.0f);
    const bool bStopLabel = bCanFollow && Data.bFollowing;
    if (SUI::Button(bStopLabel ? "Stop Recording" : "Record", bStopLabel ? EUIButton::Alert : EUIButton::Outline, bStopLabel ? EUIIcon::Stop : EUIIcon::None))
    {
        FInsights::ToggleFollowing(Data);
    }
    SUI::Tooltip(bCanFollow ? (bStopLabel ? "Stop taking new frames, to look at them." : "Take new frames again; the newest is shown.") : "Leave the file and show this program's frames again.");
    SUI::SameLine();
    if (SUI::Button("Open Trace\xE2\x80\xA6", EUIButton::Outline, EUIIcon::FolderOpen))
    {
        FInsights::OpenTraceDialog(Data, Application);
    }
    SUI::Tooltip("Show an .mtrace file (trace.open)");
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Save, "Save the shown frames as an .mtrace file in the traces folder (trace.save)", EUIButton::Outline))
    {
        const TResult<FString> Saved = FInsights::SaveTrace(Data);
        SUI::Notify(Saved.IsOk() ? EUINotify::Success : EUINotify::Error, Saved.IsOk() ? FString::Format("Saved {}", Saved.GetValue()) : Saved.GetError().Message);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::ExternalLink, "Write the shown frames as a Chrome trace, for chrome://tracing and Perfetto (trace.export)", EUIButton::Outline))
    {
        const TResult<FString> Exported = FInsights::ExportTrace(Data);
        SUI::Notify(Exported.IsOk() ? EUINotify::Success : EUINotify::Error, Exported.IsOk() ? FString::Format("Exported {}", Exported.GetValue()) : Exported.GetError().Message);
    }

    // The timeline's window
    SUI::SameLine(16.0f);
    if (SUI::ToolButton("\xE2\x88\x92", EUIIcon::None, EUITone::Muted, SUI::GetFieldHeight()))
    {
        FInsights::Zoom(Data, 0.5);
    }
    SUI::Tooltip("Zoom out (Ctrl and the mouse wheel over the timeline)");
    SUI::SameLine();
    if (SUI::ToolButton("+", EUIIcon::None, EUITone::Muted, SUI::GetFieldHeight()))
    {
        FInsights::Zoom(Data, 2.0);
    }
    SUI::Tooltip("Zoom in, on the selected zone when there is one");
    SUI::SameLine();
    if (SUI::Button("Fit Frame", EUIButton::Outline))
    {
        FInsights::FitFrame(Data);
    }
    SUI::SameLine();
    if (SUI::ToolButton("\xE2\x97\x80", EUIIcon::None, EUITone::Muted, SUI::GetFieldHeight()))
    {
        FInsights::Pan(Data, -1);
    }
    SUI::Tooltip("Earlier");
    SUI::SameLine();
    if (SUI::ToolButton("\xE2\x96\xB6", EUIIcon::None, EUITone::Muted, SUI::GetFieldHeight()))
    {
        FInsights::Pan(Data, 1);
    }
    SUI::Tooltip("Later");
    if (const FTraceFrame* const Frame = FInsights::GetSelectedFrame(Data))
    {
        const FInsightsWindow Window = FInsights::GetWindow(Data, *Frame);
        SUI::SameLine();
        SUI::TextInFont(FString::Format("{} \xE2\x80\x93 {} \xC2\xB7 {:g}\xC3\x97", FInsights::FormatMilliseconds(Window.Start), FInsights::FormatMilliseconds(Window.End), Data.Zoom), EUIFont::MonoSmall, EUITone::Muted);
    }

    static constexpr FStringView NextHitchLabel = "Next Hitch \xE2\x80\xBA";
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth(NextHitchLabel));
    if (SUI::Button(NextHitchLabel, EUIButton::Alert))
    {
        FInsights::SelectNextHitch(Data);
    }
    SUI::Tooltip("Select the next frame slower than 16.7 ms.");
}

void SInsights::DrawSessions(float Width, float Height)
{
    SUI::BeginRegion("Sessions", {Width, Height}, true);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::SectionLabel("Sessions");
    const TArray<FInsightsSession> Sessions = FInsights::GetSessions(Data, Application);
    for (int32 Index = 0; Index < Sessions.Num(); ++Index)
    {
        const FInsightsSession& Session = Sessions[Index];
        const SUICanvas Row(FString::Format("Session.{}", Index), {SUI::GetAvailableSize().X, SUI::Scaled(36.0f)});
        const FVector2 Size = Row.GetSize();
        const FColor Fill = Session.bShown ? Colors.Accent.WithAlpha(46) : (Row.IsHovered() ? Colors.Hover : (Index % 2 == 0 ? Colors.Panel : Colors.RowAlt));
        Row.FillRect(FVector2::Zero(), Size, Fill);
        const bool bRunning = Session.Kind == EInsightsSessionKind::ThisProgram || Session.Kind == EInsightsSessionKind::Live;
        Row.FillCircle({SUI::Scaled(10.0f), SUI::Scaled(12.0f)}, SUI::Scaled(3.0f), bRunning ? Colors.Ok : Colors.TextFaint);
        Row.TextInBox({SUI::Scaled(20.0f), SUI::Scaled(4.0f)}, {Size.X - SUI::Scaled(4.0f), SUI::Scaled(20.0f)}, Session.Name, Colors.Text);
        {
            const SUIFontScope Small(EUIFont::MonoSmall);
            Row.TextInBox({SUI::Scaled(20.0f), SUI::Scaled(19.0f)}, {Size.X - SUI::Scaled(4.0f), Size.Y}, Session.Detail, Session.Kind == EInsightsSessionKind::Live ? Colors.Ok : Colors.TextFaint);
        }
        if (Row.IsHovered() && !Session.Path.IsEmpty())
        {
            SUI::Tooltip(Session.Path);
        }
        if (Row.WasClicked())
        {
            if (const TResult<void> Shown = FInsights::ShowSession(Data, Session); Shown.IsError())
            {
                SUI::Notify(EUINotify::Error, Shown.GetError().Message);
            }
        }
    }

    SUI::Space(8.0f);
    SUI::SectionLabel("Trace channels");
    for (const FInsightsChannel& Channel : FInsights::GetChannels())
    {
        bool bOn = Channel.bOn;
        if (SUI::Checkbox(Channel.Name, bOn) && Channel.Channel.IsSet())
        {
            FTrace::SetChannel(Channel.Channel.GetValue(), bOn);
        }
        if (!Channel.Channel.IsSet())
        {
            SUI::Tooltip("Frames are always recorded.");
        }
        SUI::SameLine();
        SUI::AlignRight(SUI::MeasureText(Channel.Cost, EUIFont::MonoSmall) + SUI::Scaled(4.0f));
        SUI::TextInFont(Channel.Cost, EUIFont::MonoSmall, EUITone::Faint);
    }
    SUI::Space(4.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        SUI::TextWrapped("Channels choose what this program records, and what programs this panel listens to send. An off channel costs one check; Shipping builds compile tracing out.", EUITone::Faint);
    }
    SUI::EndRegion();
}

void SInsights::DrawCenter(float Width, float Height)
{
    SUI::BeginRegion("Center", {Width, Height});
    const FTraceFrame* const Frame = FInsights::GetSelectedFrame(Data);
    if (Frame == nullptr)
    {
        SUI::Text("No frames yet.", EUITone::Faint);
        SUI::EndRegion();
        return;
    }
    DrawFrameGraph(FMath::Clamp(Height * 0.2f, SUI::Scaled(40.0f), SUI::Scaled(96.0f)));

    // The timeline takes what it needs, leaving room for the tabs
    float Needed = SUI::Scaled(22.0f);
    for (const FInsightsLane& Lane : FInsights::GetLanes(*Frame))
    {
        Needed += FMath::Max(static_cast<float>(Lane.Rows) * SUI::Scaled(19.0f) + SUI::Scaled(8.0f), SUI::Scaled(40.0f));
    }
    const float Room = SUI::GetAvailableSize().Y;
    SUI::BeginRegion("Timeline", {0.0f, FMath::Max(FMath::Min(Needed, Room - SUI::Scaled(190.0f)), SUI::Scaled(48.0f))});
    DrawTimeline(*Frame);
    SUI::EndRegion();

    if (SUI::BeginTabs("InsightsTabs"))
    {
        if (SUI::BeginTab("Timers"))
        {
            DrawTimers();
            SUI::EndTab();
        }
        if (SUI::BeginTab("Counters"))
        {
            DrawCounters();
            SUI::EndTab();
        }
        if (SUI::BeginTab("Log"))
        {
            DrawLog();
            SUI::EndTab();
        }
        SUI::EndTabs();
    }
    SUI::EndRegion();
}

void SInsights::DrawFrameGraph(float GraphHeight)
{
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const int32 Selected = FInsights::GetSelectedPlace(Data);

    // The header: the name, the count and the legend
    {
        const SUICanvas Header("FrameHeader", {SUI::GetAvailableSize().X, SUI::Scaled(24.0f)});
        const FVector2 Size = Header.GetSize();
        Header.FillRect(FVector2::Zero(), Size, Colors.PanelHeader);
        const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
        float X = SUI::Scaled(10.0f);
        {
            const SUIFontScope Strong(EUIFont::Strong);
            Header.Text({X, TextTop}, "Frames", Colors.Text);
            X += SUI::MeasureText("Frames", EUIFont::Strong) + SUI::Scaled(10.0f);
        }
        const FString Count = FString::Format("{} frames \xC2\xB7 click a bar", Frames.Num());
        Header.Text({X, TextTop}, Count, Colors.TextFaint);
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
            Header.Text({Right - LabelWidth, TextTop}, Legend[Index].Label, Colors.TextFaint);
            const float Swatch = SUI::Scaled(8.0f);
            const float SwatchLeft = Right - LabelWidth - SUI::Scaled(4.0f) - Swatch;
            Header.FillRect({SwatchLeft, (Size.Y - Swatch) * 0.5f}, {SwatchLeft + Swatch, (Size.Y + Swatch) * 0.5f}, GetSpeedColor(Legend[Index].Speed));
            Right = SwatchLeft - SUI::Scaled(10.0f);
        }
    }

    const SUICanvas Canvas("FrameGraph", {SUI::GetAvailableSize().X, GraphHeight});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Field);
    const float BarsHeight = Size.Y - SUI::Scaled(6.0f);
    const float BarWidth = Size.X / static_cast<float>(FMath::Max(Frames.Num(), 60));
    const float FirstX = Size.X - BarWidth * static_cast<float>(Frames.Num());
    for (int32 Place = 0; Place < Frames.Num(); ++Place)
    {
        const double Milliseconds = Frames[Place].GetMilliseconds();
        const float Height = static_cast<float>(FMath::Min(Milliseconds / FInsights::GraphTopMilliseconds, 1.0)) * BarsHeight;
        const float X = FirstX + BarWidth * static_cast<float>(Place);
        const FColor Color = Place == Selected ? Colors.Accent : GetSpeedColor(FInsights::GetFrameSpeed(Milliseconds));
        Canvas.FillRect({X, Size.Y - Height}, {X + FMath::Max(BarWidth * 0.8f, 1.0f), Size.Y}, Color);
    }

    // Dashed budget lines for 60 and 120 frames per second, labelled on the right
    struct FBudget
    {
        double Milliseconds;
        FStringView Label;
        FColor Color;
    };
    const FBudget Budgets[] = {{FInsights::Budget60Milliseconds, "16.7 ms \xC2\xB7 60 fps", Colors.Error}, {FInsights::Budget120Milliseconds, "8.3 ms \xC2\xB7 120 fps", Colors.Warning}};
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        for (const FBudget& Budget : Budgets)
        {
            const float Y = Size.Y - static_cast<float>(Budget.Milliseconds / FInsights::GraphTopMilliseconds) * BarsHeight;
            Canvas.DashedLine({0.0f, Y}, {Size.X, Y}, Budget.Color.WithAlpha(120), SUI::Scaled(4.0f), SUI::Scaled(3.0f));
            const float LabelWidth = SUI::MeasureText(Budget.Label, EUIFont::MonoSmall);
            Canvas.Text({Size.X - LabelWidth - SUI::Scaled(6.0f), Y - SUI::GetLineHeight(EUIFont::MonoSmall)}, Budget.Label, Budget.Color);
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

void SInsights::DrawTimeline(const FTraceFrame& Frame)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float RowHeight = SUI::Scaled(19.0f);
    const float ZoneHeight = SUI::Scaled(17.0f);
    const float LabelWidth = SUI::Scaled(110.0f);
    const float RulerHeight = SUI::Scaled(22.0f);
    const FInsightsWindow Window = FInsights::GetWindow(Data, Frame);
    const double Span = FMath::Max(Window.End - Window.Start, 0.000001);

    // One track per thread, one row per depth
    const TArray<FInsightsLane> Lanes = FInsights::GetLanes(Frame);
    TArray<float> LaneTop;
    float ContentHeight = RulerHeight;
    for (const FInsightsLane& Lane : Lanes)
    {
        LaneTop.Add(ContentHeight);
        ContentHeight += FMath::Max(static_cast<float>(Lane.Rows) * RowHeight + SUI::Scaled(8.0f), SUI::Scaled(40.0f));
    }

    const SUICanvas Canvas("TimelineCanvas", {SUI::GetAvailableSize().X, ContentHeight});
    const FVector2 Size = Canvas.GetSize();
    const float TrackWidth = Size.X - LabelWidth;
    const auto ToX = [&Frame, &Window, Span, LabelWidth, TrackWidth](uint64 Nanoseconds)
    {
        const double Milliseconds = static_cast<double>(Nanoseconds - Frame.StartNanoseconds) / 1.0e6;
        return LabelWidth + static_cast<float>((Milliseconds - Window.Start) / Span) * TrackWidth;
    };

    // The tracks: a label column with the thread's name, then its zones
    for (int32 LaneIndex = 0; LaneIndex < Lanes.Num(); ++LaneIndex)
    {
        const int32 Thread = Lanes[LaneIndex].Thread;
        const float Top = LaneTop[LaneIndex];
        const float Bottom = LaneIndex + 1 < Lanes.Num() ? LaneTop[LaneIndex + 1] : Size.Y;
        Canvas.FillRect({0.0f, Top}, {Size.X, Bottom}, LaneIndex % 2 == 0 ? Colors.Panel : Colors.RowAlt);
        Canvas.Line({LabelWidth - 0.5f, Top}, {LabelWidth - 0.5f, Bottom}, Colors.LineSoft);
        {
            const SUIFontScope Strong(EUIFont::Strong);
            Canvas.Text({SUI::Scaled(10.0f), Top + SUI::Scaled(5.0f)}, FInsights::GetThreadName(Thread), Colors.Text);
        }
        const SUIFontScope Small(EUIFont::Small);
        Canvas.Text({SUI::Scaled(10.0f), Top + SUI::Scaled(5.0f) + SUI::GetLineHeight(EUIFont::Strong)}, FInsights::GetThreadRole(Thread), Colors.TextFaint);
    }

    int32 Hovered = IndexNone;
    const FVector2 Mouse = Canvas.GetMousePosition();
    {
        const SUIFontScope Small(EUIFont::Small);
        for (int32 Index = 0; Index < Frame.Zones.Num(); ++Index)
        {
            const FTraceZone& Zone = Frame.Zones[Index];
            const float X0 = FMath::Max(ToX(Zone.StartNanoseconds), LabelWidth);
            const float X1 = FMath::Min(ToX(Zone.EndNanoseconds), Size.X);
            if (X1 < LabelWidth || X0 > Size.X)
            {
                continue;
            }
            const int32 LaneIndex = Lanes.IndexOfByPredicate([&Zone](const FInsightsLane& Lane) { return Lane.Thread == Zone.Thread; });
            const float Y0 = LaneTop[LaneIndex] + SUI::Scaled(4.0f) + static_cast<float>(Zone.Depth) * RowHeight;
            const FVector2 Min{X0, Y0};
            const FVector2 Max{FMath::Max(X1, X0 + 1.0f), Y0 + ZoneHeight};

            const FStringView Name(Zone.Name != nullptr ? Zone.Name : "");
            const bool bDimmed = !Data.HighlightedTimer.IsEmpty() && Name != Data.HighlightedTimer;
            Canvas.FillRect(Min, Max, bDimmed ? FInsights::GetZoneColor(Name).WithAlpha(80) : FInsights::GetZoneColor(Name), SUI::Scaled(2.0f));
            if (Index == Data.SelectedZone)
            {
                Canvas.StrokeRect(Min, Max, Colors.Accent, SUI::Scaled(1.5f), SUI::Scaled(2.0f));
            }

            // The name and the time when they fit; otherwise the name, cut where the bar ends
            const double Milliseconds = static_cast<double>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6;
            const FString Label = FString::Format("{}  {}", Name, FInsights::FormatMilliseconds(Milliseconds));
            const float Room = Max.X - Min.X - SUI::Scaled(8.0f);
            if (Room >= SUI::Scaled(6.0f))
            {
                const FVector2 TextPosition{Min.X + SUI::Scaled(4.0f), Min.Y + (ZoneHeight - SUI::GetLineHeight(EUIFont::Small)) * 0.5f};
                Canvas.TextInBox(TextPosition, {Max.X - SUI::Scaled(4.0f), Max.Y}, SUI::MeasureText(Label, EUIFont::Small) <= Room ? FStringView(Label) : Name, Colors.Text);
            }
            if (Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.X <= Max.X && Mouse.Y >= Min.Y && Mouse.Y <= Max.Y)
            {
                Hovered = Index;
            }
        }
    }

    // The ruler: the frame's number, and a tick at round times across the window
    Canvas.FillRect(FVector2::Zero(), {Size.X, RulerHeight}, Colors.PanelHeader);
    Canvas.Line({0.0f, RulerHeight - 0.5f}, {Size.X, RulerHeight - 0.5f}, Colors.LineSoft);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text({SUI::Scaled(10.0f), (RulerHeight - SUI::GetLineHeight(EUIFont::Strong)) * 0.5f}, FString::Format("Frame {}", Frame.Index), Colors.Text);
    }
    const double Rough = Span / 8.0;
    const double Power = std::pow(10.0, std::floor(std::log10(Rough)));
    const double Mantissa = Rough / Power;
    const double Step = (Mantissa < 1.5 ? 1.0 : (Mantissa < 3.5 ? 2.0 : (Mantissa < 7.5 ? 5.0 : 10.0))) * Power;
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        for (double Tick = std::ceil(Window.Start / Step) * Step; Tick < Window.End; Tick += Step)
        {
            const float X = LabelWidth + static_cast<float>((Tick - Window.Start) / Span) * TrackWidth;
            if (X < LabelWidth + 1.0f)
            {
                continue;
            }
            Canvas.Line({X, SUI::Scaled(4.0f)}, {X, RulerHeight - SUI::Scaled(4.0f)}, Colors.Line);
            Canvas.Text({X + SUI::Scaled(3.0f), SUI::Scaled(4.0f)}, FInsights::FormatMilliseconds(Tick), Colors.TextFaint);
        }
    }

    if (Hovered != IndexNone)
    {
        const FTraceZone& Zone = Frame.Zones[Hovered];
        SUI::Tooltip(FString::Format("{} \xC2\xB7 {}", Zone.Name, FInsights::FormatMilliseconds(static_cast<double>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6)));
    }
    if (Canvas.WasClicked())
    {
        FInsights::SelectZone(Data, Hovered);
    }
    if (Canvas.IsHovered() && SUI::IsCtrlDown() && Canvas.GetWheel() != 0.0f && Mouse.X > LabelWidth)
    {
        FInsights::Zoom(Data, Canvas.GetWheel() > 0.0f ? 1.25 : 0.8, Window.Start + static_cast<double>((Mouse.X - LabelWidth) / TrackWidth) * Span);
    }
}

void SInsights::DrawTimers()
{
    static constexpr FStringView Ranges[] = {"This frame", "40 frames"};
    int32 Range = Data.bTimersOverFrames ? 1 : 0;
    if (SUI::Segmented("TimerRange", Ranges, Range))
    {
        FInsights::SetTimersOverFrames(Data, Range == 1);
    }
    SUI::SameLine();
    SUI::TextInFont("Click a timer to pick out its zones in the timeline.", EUIFont::Small, EUITone::Faint);

    static constexpr FUIColumn Columns[] = {{"Timer"}, {"Count", 70.0f}, {"Inclusive", 90.0f}, {"Exclusive", 90.0f}, {"Average", 80.0f}, {"Max", 80.0f}};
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
    for (const FTraceTimer& Timer : FInsights::GetTimers(Data))
    {
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(Timer.Name, Timer.Name == Data.HighlightedTimer))
        {
            FInsights::HighlightTimer(Data, Timer.Name);
        }
        SUI::Swatch(FInsights::GetZoneColor(Timer.Name));
        SUI::SameLine(6.0f);
        SUI::Text(Timer.Name);
        SUI::TableColumn();
        Number(FString::Format("{}", Timer.Count), EUITone::Muted);
        SUI::TableColumn();
        Number(FInsights::FormatMilliseconds(Timer.InclusiveMilliseconds), EUITone::Normal);
        SUI::TableColumn();
        Number(FInsights::FormatMilliseconds(Timer.ExclusiveMilliseconds), EUITone::Muted);
        SUI::TableColumn();
        Number(FInsights::FormatMilliseconds(Timer.InclusiveMilliseconds / static_cast<double>(FMath::Max(Timer.Count, 1))), EUITone::Muted);
        SUI::TableColumn();
        Number(FInsights::FormatMilliseconds(Timer.MaxMilliseconds), Timer.MaxMilliseconds > FInsights::LongZoneMilliseconds ? EUITone::Error : EUITone::Muted);
    }
    SUI::EndTable();
}

void SInsights::DrawCounters()
{
    const TArray<FInsightsCounter> Counters = FInsights::GetCounters(Data);
    if (Counters.IsEmpty())
    {
        SUI::Text("No counters in these frames. ENGINE_TRACE_COUNTER records one while the Counters channel is on.", EUITone::Faint);
        return;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const TArrayView<const FTraceFrame> Frames = FInsights::GetFrames(Data);
    const int32 Selected = FInsights::GetSelectedPlace(Data);
    static constexpr FColor Lines[] = {FColor::FromHex(0x86A9F4), FColor::FromHex(0x7DCB9A), FColor::FromHex(0xC2A6F4), FColor::FromHex(0xE6B061)};
    SUI::BeginRegion("Counters", {0.0f, 0.0f});
    for (int32 Index = 0; Index < Counters.Num(); ++Index)
    {
        const FInsightsCounter& Counter = Counters[Index];
        const SUICanvas Row(FString::Format("Counter.{}", Index), {SUI::GetAvailableSize().X, SUI::Scaled(44.0f)});
        const FVector2 Size = Row.GetSize();
        const float GraphLeft = SUI::Scaled(180.0f);
        const float GraphWidth = FMath::Max(Size.X - GraphLeft - SUI::Scaled(8.0f), 1.0f);
        Row.FillRect(FVector2::Zero(), Size, Index % 2 == 0 ? Colors.Panel : Colors.RowAlt);
        Row.Text({SUI::Scaled(10.0f), SUI::Scaled(6.0f)}, Counter.Name, Colors.Text);
        const TOptional<double> Value = Counter.Values.IsValidIndex(Selected) ? Counter.Values[Selected] : TOptional<double>();
        {
            const SUIFontScope Mono(EUIFont::MonoSmall);
            Row.Text({SUI::Scaled(10.0f), SUI::Scaled(24.0f)}, Value.IsSet() ? FString::Format("{:g}", Value.GetValue()) : FString("\xE2\x80\x94"), Colors.TextFaint);
        }

        // The values as a line over every shown frame, with the selected frame marked
        const auto ToPoint = [&Counter, GraphLeft, GraphWidth, &Size](int32 Place, double Number)
        {
            const float X = GraphLeft + GraphWidth * static_cast<float>(Place) / static_cast<float>(FMath::Max(Counter.Values.Num() - 1, 1));
            const float Y = Size.Y - SUI::Scaled(4.0f) - static_cast<float>(Number / FMath::Max(Counter.Max, 1.0e-9)) * (Size.Y - SUI::Scaled(8.0f));
            return FVector2{X, Y};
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
        Row.Line({MarkX, 0.0f}, {MarkX, Size.Y}, Colors.Text.WithAlpha(160));

        const FVector2 Mouse = Row.GetMousePosition();
        if (Row.IsHovered() && Mouse.X >= GraphLeft && !Frames.IsEmpty())
        {
            const int32 Place = FMath::Clamp(static_cast<int32>(std::round((Mouse.X - GraphLeft) / GraphWidth * static_cast<float>(FMath::Max(Frames.Num() - 1, 1)))), 0, Frames.Num() - 1);
            const TOptional<double> Hovered = Counter.Values.IsValidIndex(Place) ? Counter.Values[Place] : TOptional<double>();
            SUI::Tooltip(FString::Format("Frame {} \xC2\xB7 {}", Frames[Place].Index, Hovered.IsSet() ? FString::Format("{:g}", Hovered.GetValue()) : FString("not recorded")));
            if (Row.WasClicked())
            {
                FInsights::SelectFrame(Data, Frames[Place].Index);
            }
        }
    }
    SUI::EndRegion();
}

void SInsights::DrawLog()
{
    const TArray<FInsightsLogLine> Lines = FInsights::GetLogLines(Data);
    if (Lines.IsEmpty())
    {
        SUI::Text("No log lines in these frames. The Log channel records them while it is on.", EUITone::Faint);
        return;
    }
    static constexpr FUIColumn Columns[] = {{"Frame", 80.0f}, {"Category", 120.0f}, {"Message"}};
    if (!SUI::BeginTable("Log", Columns))
    {
        return;
    }
    const FTraceFrame* const Selected = FInsights::GetSelectedFrame(Data);
    for (int32 Index = 0; Index < Lines.Num(); ++Index)
    {
        const FInsightsLogLine& Line = Lines[Index];
        const EUITone Tone = Line.Message->Level == ELogLevel::Error ? EUITone::Error : (Line.Message->Level == ELogLevel::Warning ? EUITone::Warning : EUITone::Normal);
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(FString::Format("Log.{}", Index), Selected != nullptr && Selected->Index == Line.Frame))
        {
            FInsights::SelectFrame(Data, Line.Frame);
        }
        SUI::TextMono(FString::Format("F{}", Line.Frame), EUITone::Faint);
        SUI::TableColumn();
        SUI::TextMono(Line.Message->Category, Tone == EUITone::Normal ? EUITone::Muted : Tone);
        SUI::TableColumn();
        SUI::TextMono(Line.Message->Text, Tone);
    }
    SUI::EndTable();
}

void SInsights::DrawDetails(float Width, float Height)
{
    SUI::BeginRegion("Details", {Width, Height}, true);
    const FInsightsDetails Details = FInsights::GetDetails(Data);
    if (Data.SelectedZone != IndexNone)
    {
        if (SUI::Button("\xE2\x80\xB9 Frame", EUIButton::Ghost))
        {
            FInsights::SelectZone(Data, IndexNone);
        }
        SUI::SameLine();
    }
    SUI::Heading(Details.Title);

    static constexpr FUIColumn Columns[] = {{"Fact", 110.0f}, {"Value"}};
    if (!Details.Facts.IsEmpty() && SUI::BeginTable("Facts", Columns, SUI::GetTableHeight(Details.Facts.Num(), false), false))
    {
        for (const FInsightsFact& Fact : Details.Facts)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::Text(Fact.Label, EUITone::Muted);
            SUI::TableColumn();
            SUI::TextClipped(Fact.Value, SUI::GetAvailableSize().X, Fact.bWarning ? EUITone::Error : EUITone::Normal);
            if (Fact.Value.Len() > 24)
            {
                SUI::Tooltip(Fact.Value);
            }
        }
        SUI::EndTable();
    }
    if (!Details.Budget.IsEmpty())
    {
        DrawBudget(Details);
    }
    if (!Details.Children.IsEmpty())
    {
        SUI::Space(6.0f);
        SUI::SectionLabel("Children");
        const FTraceFrame* const Frame = FInsights::GetSelectedFrame(Data);
        static constexpr FUIColumn ChildColumns[] = {{"Name"}, {"Time", 70.0f}};
        if (Frame != nullptr && SUI::BeginTable("Children", ChildColumns, SUI::GetTableHeight(Details.Children.Num(), false), false))
        {
            for (const int32 Child : Details.Children)
            {
                const FTraceZone& Zone = Frame->Zones[Child];
                const FString Time = FInsights::FormatMilliseconds(static_cast<double>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6);
                SUI::TableRow();
                SUI::TableColumn();
                if (SUI::SelectableRow(FString::Format("Child.{}", Child), false))
                {
                    FInsights::SelectZone(Data, Child);
                }
                SUI::Swatch(FInsights::GetZoneColor(Zone.Name));
                SUI::SameLine(6.0f);
                SUI::Text(Zone.Name);
                SUI::TableColumn();
                SUI::AlignRight(SUI::MeasureText(Time, EUIFont::Mono));
                SUI::TextMono(Time, EUITone::Muted);
            }
            SUI::EndTable();
        }
    }
    if (!Details.Hint.IsEmpty())
    {
        SUI::Space(6.0f);
        SUI::Message(EUITone::Accent, Details.Hint);
    }
    SUI::EndRegion();
}

void SInsights::DrawBudget(const FInsightsDetails& Details)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::Space(6.0f);
    SUI::SectionLabel("Frame budget \xC2\xB7 16.7 ms");
    {
        const SUICanvas Bar("Budget", {SUI::GetAvailableSize().X, SUI::Scaled(14.0f)});
        const FVector2 Size = Bar.GetSize();
        Bar.FillRect(FVector2::Zero(), Size, Colors.Field, SUI::Scaled(2.0f));
        float X = 0.0f;
        for (const FInsightsBudgetPart& Part : Details.Budget)
        {
            const float Width = FMath::Min(static_cast<float>(Part.Milliseconds / FInsights::Budget60Milliseconds) * Size.X, Size.X - X);
            if (Width <= 0.0f)
            {
                break;
            }
            Bar.FillRect({X, 0.0f}, {X + FMath::Max(Width, 1.0f), Size.Y}, FInsights::GetZoneColor(Part.Name));
            if (Bar.IsHovered() && Bar.GetMousePosition().X >= X && Bar.GetMousePosition().X < X + Width)
            {
                SUI::Tooltip(FString::Format("{} \xC2\xB7 {}", Part.Name, FInsights::FormatMilliseconds(Part.Milliseconds)));
            }
            X += Width;
        }
    }
    for (const FInsightsBudgetPart& Part : Details.Budget)
    {
        SUI::Swatch(FInsights::GetZoneColor(Part.Name));
        SUI::SameLine(6.0f);
        SUI::TextInFont(FString::Format("{} {}", Part.Name, FInsights::FormatMilliseconds(Part.Milliseconds)), EUIFont::Small, EUITone::Muted);
    }
}

FColor SInsights::GetSpeedColor(EFrameSpeed Speed)
{
    switch (Speed)
    {
    case EFrameSpeed::Fast:       return FColor::FromHex(0x4C7A5E);
    case EFrameSpeed::OverBudget: return FColor::FromHex(0xB98A3E);
    case EFrameSpeed::Hitch:      return FColor::FromHex(0xC24A55);
    }
    return FColor::FromHex(0x4C7A5E);
}

#endif
