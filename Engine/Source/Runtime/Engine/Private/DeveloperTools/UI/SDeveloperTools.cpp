#include "DeveloperTools/UI/SDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Application/UI/SViewMenu.h"
    #include "DeveloperTools/Library/FDeveloperTools.h"
    #include "Input/MInput.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"
    #include "UI/MUIContext.h"

// Ids of the engine's panels
static constexpr FStringView StatsPanelId = "Debug.Stats";
static constexpr FStringView LogPanelId = "Debug.Output";
static constexpr FStringView InsightsPanelId = "Debug.Insights";
static constexpr FLogCategory LogInsights{"Insights"};

SDeveloperTools::SDeveloperTools(MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InConsoleKey)
    : Application(InApplication), Console(InApplication, InConsoleKey), InputPanel(InApplication)
{
    Data.ToggleKey = InToggleKey;
}

SDeveloperTools::~SDeveloperTools()
{
    ENGINE_CHECKF(!Data.bStarted, "Call Stop before destroying the developer tools.");
}

void SDeveloperTools::Start()
{
    MUIPanelRegistry& Panels = Application.GetUI().GetPanels();
    Panels.Register({
        .Id = FString(StatsPanelId),
        .Title = "Stats",
        .Group = "Debug",
        .Icon = EUIIcon::Info,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawStatsPanel();
        },
    });
    Panels.Register({
        .Id = FString(LogPanelId),
        .Title = "Output Log",
        .Group = "Debug",
        .Icon = EUIIcon::Terminal,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawLogPanel();
        },
    });
    Panels.Register({
        .Id = FString(InsightsPanelId),
        .Title = "Insights",
        .Group = "Debug",
        .Icon = EUIIcon::History,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            DrawInsightsPanel();
        },
    });
    Console.Start();
    InputPanel.Start();
    RegisterTraceCommands();

    // -Trace=Frames-1-600.mtrace shows a saved trace from the start, as the Insights viewer does
    if (const TOptional<FString> Trace = Application.GetCommandLine().GetValue("Trace"))
    {
        if (const TResult<void> Opened = FDeveloperTools::OpenTrace(Data, Trace.GetValue()); Opened.IsError())
        {
            FLog::Error(LogInsights, "{}", Opened.GetError().Message);
        }
        Application.GetUI().FocusPanel(InsightsPanelId);
    }
    Data.bStarted = true;
}

void SDeveloperTools::RegisterTraceCommands()
{
    MConsole& Target = Application.GetConsole();
    Target.RegisterCommand({
        .Name = "trace.save",
        .Description = "Save the frames Insights shows as an .mtrace file in the traces folder",
        .Run = [this](MConsole& Out, TArrayView<const FString>)
        {
            const TResult<FString> Saved = FDeveloperTools::SaveTrace(Data);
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
            const TResult<void> Opened = FDeveloperTools::OpenTrace(Data, Arguments[0]);
            Out.Print(Opened.IsOk() ? FString::Format("Showing {}", Arguments[0]) : Opened.GetError().Message, Opened.IsOk() ? EConsoleTone::Success : EConsoleTone::Error);
            Application.GetUI().FocusPanel(InsightsPanelId);
        },
    });
    Target.RegisterCommand({
        .Name = "trace.export",
        .Description = "Write the frames Insights shows as a Chrome trace JSON file, for chrome://tracing and Perfetto",
        .Run = [this](MConsole& Out, TArrayView<const FString>)
        {
            const TResult<FString> Exported = FDeveloperTools::ExportTrace(Data);
            Out.Print(Exported.IsOk() ? FString::Format("Exported {}", Exported.GetValue()) : Exported.GetError().Message, Exported.IsOk() ? EConsoleTone::Success : EConsoleTone::Error);
        },
    });
    Target.RegisterCommand({
        .Name = "trace.live",
        .Description = "Show the live trace in Insights again",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            FDeveloperTools::ShowLiveTrace(Data);
        },
    });
}

void SDeveloperTools::Stop()
{
    if (!Data.bStarted)
    {
        return;
    }
    Application.GetUI().GetPanels().Unregister(StatsPanelId);
    Application.GetUI().GetPanels().Unregister(LogPanelId);
    Application.GetUI().GetPanels().Unregister(InsightsPanelId);
    for (const FStringView Name : {"trace.save", "trace.open", "trace.export", "trace.live"})
    {
        Application.GetConsole().UnregisterCommand(Name);
    }
    Console.Stop();
    InputPanel.Stop();
    Data.bStarted = false;
}

void SDeveloperTools::Update()
{
    FDeveloperTools::Update(Data, Application);
    if (FDeveloperTools::IsMenuBarShown(Data, Application))
    {
        DrawMenuBar();
    }
    Console.Update();
    InputPanel.Update();
}

void SDeveloperTools::DrawMenuBar()
{
    if (!SUI::BeginMainMenuBar())
    {
        return;
    }

    SUI::MenuBarBrand("Moon");
    if (SUI::BeginMenu("Window"))
    {
        SUI::PanelMenuItems();
        SUI::LayoutMenuItems();
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("View"))
    {
        SViewMenu::DrawItems(Application);
        SUI::EndMenu();
    }
    SUI::Text(FString::Format("{} hides this", MInput::GetKeyName(Data.ToggleKey.GetValue())), EUITone::Faint);
    SUI::LayoutStatus();
    SUI::EndMainMenuBar();
}

void SDeveloperTools::DrawStatsPanel()
{
    if (!SUI::BeginProperties("Stats"))
    {
        return;
    }
    for (const FStatRow& Row : FDeveloperTools::GetStats(Application))
    {
        SUI::Property(Row.Label);
        if (Row.bMono)
        {
            SUI::TextMono(Row.Value);
        }
        else
        {
            SUI::Text(Row.Value);
        }
    }
    SUI::EndProperties();
}

void SDeveloperTools::DrawLogPanel()
{
    const FLogView Log = FDeveloperTools::GetLog(Data, LogHistory);

    // The levels, the filter, Clear, and how many lines show
    static constexpr FStringView Levels[] = {"All", "Warnings", "Errors"};
    int32 Level = Data.LogLevelFilter;
    if (SUI::Segmented("Level", Levels, Level))
    {
        FDeveloperTools::SetLogLevel(Data, Level);
    }
    SUI::SameLine();
    const FString Count = FString::Format("{} of {} lines", Log.Shown.Num(), Log.Total);
    const float EndWidth = SUI::GetButtonWidth("", EUIIcon::Delete) + SUI::MeasureText(Count, EUIFont::Small) + SUI::GetItemSpacing().X * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - EndWidth);
    FString Filter = Data.LogFilter;
    if (SUI::SearchBox("Filter", Filter, "Filter"))
    {
        FDeveloperTools::SetLogFilter(Data, Filter);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Delete, "Clear the log"))
    {
        FDeveloperTools::ClearLog(LogHistory);
    }
    SUI::SameLine();
    SUI::TextInFont(Count, EUIFont::Small, EUITone::Faint);

    SUI::BeginLog("Lines", {0.0f, 0.0f}, EUILog::Rows);
    for (const FLogLine& Line : Log.Shown)
    {
        const EUITone Tone = Line.Level == ELogLevel::Error ? EUITone::Error : (Line.Level == ELogLevel::Warning ? EUITone::Warning : (Line.Level == ELogLevel::Verbose ? EUITone::Faint : EUITone::Normal));
        SUI::LogEntry(FString::Format("{:8.3f}", Line.Seconds), Line.Category, Line.Message, Tone);
    }
    SUI::EndLog(true);
}

void SDeveloperTools::DrawInsightsPanel()
{
    const FInsightsView View = FDeveloperTools::GetInsights(Data);
    if (SUI::Button(View.bRecording ? "Stop Recording" : "Record", View.bRecording ? EUIButton::Alert : EUIButton::Outline, View.bRecording ? EUIIcon::Stop : EUIIcon::None))
    {
        FDeveloperTools::ToggleRecording(Data);
    }
    SUI::Tooltip(View.OpenedName.IsEmpty() ? FStringView(View.bRecording ? "Stop keeping frames, to look at them." : "Keep frames again; the newest is shown.") : FStringView("Leave the file and record the live trace again."));

    // The shown frames to a file, a file to show, and a Chrome trace for other viewers
    SUI::SameLine();
    if (SUI::Button("Save", EUIButton::Outline, EUIIcon::Save))
    {
        const TResult<FString> Saved = FDeveloperTools::SaveTrace(Data);
        SUI::Notify(Saved.IsOk() ? EUINotify::Success : EUINotify::Error, Saved.IsOk() ? FString::Format("Saved {}", Saved.GetValue()) : Saved.GetError().Message);
    }
    SUI::Tooltip("Save the shown frames as an .mtrace file in the traces folder (trace.save)");
    SUI::SameLine();
    if (SUI::Button("Open", EUIButton::Outline, EUIIcon::FolderOpen))
    {
        SUI::OpenPopupMenu("Insights.Open");
    }
    SUI::Tooltip("Show a saved trace instead of the live one (trace.open)");
    if (SUI::BeginPopupMenu("Insights.Open"))
    {
        const TArray<FString> Traces = FDeveloperTools::ListSavedTraces();
        if (Traces.IsEmpty())
        {
            SUI::TextInFont("No saved traces yet: Save keeps one.", EUIFont::Small, EUITone::Faint);
        }
        for (const FString& Name : Traces)
        {
            if (SUI::MenuItem(Name, "", Name == View.OpenedName))
            {
                if (const TResult<void> Opened = FDeveloperTools::OpenTrace(Data, Name); Opened.IsError())
                {
                    SUI::Notify(EUINotify::Error, Opened.GetError().Message);
                }
            }
        }
        SUI::EndPopupMenu();
    }
    SUI::SameLine();
    if (SUI::Button("Export", EUIButton::Outline, EUIIcon::ExternalLink))
    {
        const TResult<FString> Exported = FDeveloperTools::ExportTrace(Data);
        SUI::Notify(Exported.IsOk() ? EUINotify::Success : EUINotify::Error, Exported.IsOk() ? FString::Format("Exported {}: open it in chrome://tracing or Perfetto", Exported.GetValue()) : Exported.GetError().Message);
    }
    SUI::Tooltip("Write the shown frames as a Chrome trace, a JSON file that chrome://tracing and Perfetto open (trace.export)");
    if (!View.OpenedName.IsEmpty())
    {
        SUI::SameLine();
        SUI::Tag(View.OpenedName, EUITone::Accent);
        SUI::SameLine();
        if (SUI::Button("Live", EUIButton::Ghost))
        {
            FDeveloperTools::ShowLiveTrace(Data);
        }
        SUI::Tooltip("Show the live trace again (trace.live)");
    }
    SUI::SameLine();
    if (View.Selected.Index > 0)
    {
        SUI::Text(FString::Format("Frame {} \xC2\xB7 {:.2f} ms", View.Selected.Index, View.Selected.GetMilliseconds()), EUITone::Muted);
    }
    else
    {
        SUI::Text("No frames yet.", EUITone::Faint);
    }
    static constexpr FStringView NextHitchLabel = "Next Hitch \xE2\x80\xBA";
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth(NextHitchLabel) + SUI::GetFieldHeight() * 2.0f + SUI::GetItemSpacing().X * 3.0f + SUI::Scaled(8.0f));
    if (SUI::ToolButton("\xE2\x97\x80", EUIIcon::None, EUITone::Muted, SUI::GetFieldHeight()))
    {
        FDeveloperTools::SelectNearbyFrame(Data, View, -1);
    }
    SUI::Tooltip("Previous frame");
    SUI::SameLine();
    if (SUI::ToolButton("\xE2\x96\xB6", EUIIcon::None, EUITone::Muted, SUI::GetFieldHeight()))
    {
        FDeveloperTools::SelectNearbyFrame(Data, View, 1);
    }
    SUI::Tooltip("Next frame");
    SUI::SameLine();
    if (SUI::Button(NextHitchLabel, EUIButton::Alert))
    {
        FDeveloperTools::SelectNextHitch(Data, View);
    }
    SUI::Tooltip("Select the next frame slower than 16.7 ms.");
    if (View.Selected.Index == 0)
    {
        return;
    }

    DrawFrameGraph(View);
    SUI::Space(4.0f);
    DrawTimeline(View.Selected);
    SUI::Space(4.0f);
    DrawTimers(View.Selected);
}

void SDeveloperTools::DrawFrameGraph(const FInsightsView& View)
{
    const TArray<float>& Milliseconds = View.Milliseconds;
    const TArray<uint64>& Indices = View.Indices;
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FColor Fast = GetSpeedColor(EFrameSpeed::Fast);
    const FColor OverBudget = GetSpeedColor(EFrameSpeed::OverBudget);
    const FColor Hitch = GetSpeedColor(EFrameSpeed::Hitch);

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
        Header.Text({X, TextTop}, FString::Format("{} frames \xC2\xB7 click a bar", Milliseconds.Num()), Colors.TextFaint);

        struct FLegend
        {
            FColor Color;
            FStringView Label;
        };
        const FLegend Legend[] = {{Fast, "under 8.3 ms"}, {OverBudget, "over budget"}, {Hitch, "hitch over 16.7 ms"}};
        float Right = Size.X - SUI::Scaled(10.0f);
        for (int32 Index = 2; Index >= 0; --Index)
        {
            const float LabelWidth = SUI::MeasureText(Legend[Index].Label);
            Header.Text({Right - LabelWidth, TextTop}, Legend[Index].Label, Colors.TextFaint);
            const float Swatch = SUI::Scaled(8.0f);
            const float SwatchLeft = Right - LabelWidth - SUI::Scaled(4.0f) - Swatch;
            Header.FillRect({SwatchLeft, (Size.Y - Swatch) * 0.5f}, {SwatchLeft + Swatch, (Size.Y + Swatch) * 0.5f}, Legend[Index].Color);
            Right = SwatchLeft - SUI::Scaled(10.0f);
        }
    }

    const SUICanvas Canvas("FrameGraph", {SUI::GetAvailableSize().X, SUI::Scaled(104.0f)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Field);
    const float BarsHeight = Size.Y - SUI::Scaled(8.0f);

    const float BarWidth = Size.X / static_cast<float>(FDeveloperTools::GraphFrames);
    const float FirstX = Size.X - BarWidth * static_cast<float>(Milliseconds.Num());
    for (int32 Index = 0; Index < Milliseconds.Num(); ++Index)
    {
        const float Height = FMath::Min(Milliseconds[Index] / FDeveloperTools::GraphTopMilliseconds, 1.0f) * BarsHeight;
        const float X = FirstX + BarWidth * static_cast<float>(Index);
        FColor Color = GetSpeedColor(FDeveloperTools::GetFrameSpeed(Milliseconds[Index]));
        if (Indices[Index] == Data.SelectedFrameIndex || (Data.SelectedFrameIndex == 0 && Index == Milliseconds.Num() - 1))
        {
            Color = Colors.Accent;
        }
        Canvas.FillRect({X, Size.Y - Height}, {X + FMath::Max(BarWidth * 0.8f, 1.0f), Size.Y}, Color);
    }

    // Dashed budget lines for 60 and 120 frames per second, labelled on the right
    struct FBudget
    {
        float Milliseconds;
        FStringView Label;
        FColor Color;
    };
    const FBudget Budgets[] = {{FDeveloperTools::Budget60Milliseconds, "16.7 ms \xC2\xB7 60 fps", Colors.Error}, {FDeveloperTools::Budget120Milliseconds, "8.3 ms \xC2\xB7 120 fps", Colors.Warning}};
    const SUIFontScope Small(EUIFont::MonoSmall);
    for (const FBudget& Budget : Budgets)
    {
        const float Y = Size.Y - Budget.Milliseconds / FDeveloperTools::GraphTopMilliseconds * BarsHeight;
        Canvas.DashedLine({0.0f, Y}, {Size.X, Y}, Budget.Color.WithAlpha(120), SUI::Scaled(4.0f), SUI::Scaled(3.0f));
        const float LabelWidth = SUI::MeasureText(Budget.Label, EUIFont::MonoSmall);
        Canvas.Text({Size.X - LabelWidth - SUI::Scaled(6.0f), Y - SUI::GetLineHeight(EUIFont::MonoSmall)}, Budget.Label, Budget.Color);
    }

    if (Canvas.IsHovered() && !Milliseconds.IsEmpty())
    {
        const int32 Index = FMath::Clamp(static_cast<int32>((Canvas.GetMousePosition().X - FirstX) / BarWidth), 0, Milliseconds.Num() - 1);
        SUI::Tooltip(FString::Format("Frame {} \xC2\xB7 {:.2f} ms", Indices[Index], Milliseconds[Index]));
        if (Canvas.WasClicked())
        {
            FDeveloperTools::SelectFrame(Data, Indices[Index]);
        }
    }
}

void SDeveloperTools::DrawTimeline(const FTraceFrame& Frame)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float RowHeight = SUI::Scaled(19.0f);
    const float ZoneHeight = SUI::Scaled(17.0f);
    const float LabelWidth = SUI::Scaled(110.0f);
    const float RulerHeight = SUI::Scaled(22.0f);
    const double FrameMilliseconds = FMath::Max(static_cast<double>(Frame.EndNanoseconds - Frame.StartNanoseconds), 1.0) / 1.0e6;

    // One track per thread, one row per depth
    int32 MaxThread = 0;
    TArray<int32> RowsOfThread;
    for (const FTraceZone& Zone : Frame.Zones)
    {
        MaxThread = FMath::Max(MaxThread, Zone.Thread);
    }
    RowsOfThread.SetNum(MaxThread + 1);
    for (const FTraceZone& Zone : Frame.Zones)
    {
        RowsOfThread[Zone.Thread] = FMath::Max(RowsOfThread[Zone.Thread], Zone.Depth + 1);
    }
    TArray<float> ThreadTop;
    float Height = RulerHeight;
    for (int32 Thread = 0; Thread <= MaxThread; ++Thread)
    {
        ThreadTop.Add(Height);
        Height += FMath::Max(static_cast<float>(FMath::Max(RowsOfThread[Thread], 1)) * RowHeight + SUI::Scaled(8.0f), SUI::Scaled(40.0f));
    }

    const SUICanvas Canvas("Timeline", {SUI::GetAvailableSize().X, Height});
    const FVector2 Size = Canvas.GetSize();
    const float TrackWidth = Size.X - LabelWidth;
    const auto ToX = [&Frame, LabelWidth, TrackWidth, FrameMilliseconds](uint64 Nanoseconds)
    {
        return LabelWidth + static_cast<float>(static_cast<double>(Nanoseconds - Frame.StartNanoseconds) / 1.0e6 / FrameMilliseconds) * TrackWidth;
    };

    // The ruler: the frame's number, and a tick at round times
    Canvas.FillRect(FVector2::Zero(), {Size.X, RulerHeight}, Colors.PanelHeader);
    Canvas.Line({0.0f, RulerHeight - 0.5f}, {Size.X, RulerHeight - 0.5f}, Colors.LineSoft);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text({SUI::Scaled(10.0f), (RulerHeight - SUI::GetLineHeight(EUIFont::Strong)) * 0.5f}, FString::Format("Frame {}", Frame.Index), Colors.Text);
    }
    const double Step = FrameMilliseconds > 16.0 ? 2.0 : (FrameMilliseconds > 8.0 ? 1.0 : (FrameMilliseconds > 3.0 ? 0.5 : (FrameMilliseconds > 1.5 ? 0.25 : 0.1)));
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        for (double Tick = Step; Tick < FrameMilliseconds; Tick += Step)
        {
            const float X = LabelWidth + static_cast<float>(Tick / FrameMilliseconds) * TrackWidth;
            Canvas.Line({X, SUI::Scaled(4.0f)}, {X, RulerHeight - SUI::Scaled(4.0f)}, Colors.Line);
            Canvas.Text({X + SUI::Scaled(3.0f), SUI::Scaled(4.0f)}, FString::Format("{:g} ms", FMath::Round(static_cast<float>(Tick) * 100.0f) / 100.0f), Colors.TextFaint);
        }
    }

    // The tracks: a label column with the thread's name, then its zones
    for (int32 Thread = 0; Thread <= MaxThread; ++Thread)
    {
        const float Top = ThreadTop[Thread];
        const float Bottom = Thread < MaxThread ? ThreadTop[Thread + 1] : Size.Y;
        Canvas.FillRect({0.0f, Top}, {Size.X, Bottom}, Thread % 2 == 0 ? Colors.Panel : Colors.RowAlt);
        Canvas.Line({LabelWidth - 0.5f, Top}, {LabelWidth - 0.5f, Bottom}, Colors.LineSoft);
        {
            const SUIFontScope Strong(EUIFont::Strong);
            Canvas.Text({SUI::Scaled(10.0f), Top + SUI::Scaled(5.0f)}, Thread == 0 ? FString("Main thread") : FString::Format("Thread {}", Thread), Colors.Text);
        }
        const SUIFontScope Small(EUIFont::Small);
        Canvas.Text({SUI::Scaled(10.0f), Top + SUI::Scaled(5.0f) + SUI::GetLineHeight(EUIFont::Strong)}, Thread == 0 ? "game + render" : "worker", Colors.TextFaint);
    }

    const FTraceZone* Hovered = nullptr;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const SUIFontScope Small(EUIFont::Small);
    for (const FTraceZone& Zone : Frame.Zones)
    {
        const float X0 = ToX(Zone.StartNanoseconds);
        const float X1 = ToX(Zone.EndNanoseconds);
        const float Y0 = ThreadTop[Zone.Thread] + SUI::Scaled(4.0f) + static_cast<float>(Zone.Depth) * RowHeight;
        const FVector2 Min{X0, Y0};
        const FVector2 Max{FMath::Max(X1, X0 + 1.0f), Y0 + ZoneHeight};

        const FStringView Name(Zone.Name);
        const bool bDimmed = !Data.SelectedZoneName.IsEmpty() && Name != Data.SelectedZoneName;
        Canvas.FillRect(Min, Max, bDimmed ? FDeveloperTools::GetZoneColor(Name).WithAlpha(80) : FDeveloperTools::GetZoneColor(Name), SUI::Scaled(2.0f));
        if (Name == Data.SelectedZoneName)
        {
            Canvas.StrokeRect(Min, Max, Colors.Accent, SUI::Scaled(1.5f), SUI::Scaled(2.0f));
        }

        // The label shows only when all of it fits: the name alone, or the name and the time
        const float Milliseconds = static_cast<float>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6f;
        const FString Label = FString::Format("{}  {}", Name, FDeveloperTools::FormatMilliseconds(Milliseconds));
        const float Room = Max.X - Min.X - SUI::Scaled(8.0f);
        const FVector2 TextPosition{Min.X + SUI::Scaled(4.0f), Min.Y + (ZoneHeight - SUI::GetLineHeight(EUIFont::Small)) * 0.5f};
        if (SUI::MeasureText(Label, EUIFont::Small) <= Room)
        {
            Canvas.Text(TextPosition, Label, Colors.Text);
        }
        else if (SUI::MeasureText(Name, EUIFont::Small) <= Room)
        {
            Canvas.Text(TextPosition, Name, Colors.Text);
        }
        if (Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.X <= Max.X && Mouse.Y >= Min.Y && Mouse.Y <= Max.Y)
        {
            Hovered = &Zone;
        }
    }

    if (Hovered != nullptr)
    {
        const float Milliseconds = static_cast<float>(Hovered->EndNanoseconds - Hovered->StartNanoseconds) / 1.0e6f;
        SUI::Tooltip(FString::Format("{} \xC2\xB7 {}", Hovered->Name, FDeveloperTools::FormatMilliseconds(Milliseconds)));
        if (Canvas.WasClicked())
        {
            FDeveloperTools::ToggleZone(Data, Hovered->Name);
        }
    }
    else if (Canvas.WasClicked())
    {
        FDeveloperTools::ToggleZone(Data, "");
    }
}

void SDeveloperTools::DrawTimers(const FTraceFrame& Frame)
{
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
    for (const FTraceTimer& Timer : FTrace::ComputeTimers(Frame))
    {
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(Timer.Name, Timer.Name == Data.SelectedZoneName))
        {
            FDeveloperTools::ToggleZone(Data, Timer.Name);
        }
        SUI::Swatch(FDeveloperTools::GetZoneColor(Timer.Name));
        SUI::SameLine(6.0f);
        SUI::Text(Timer.Name);
        SUI::TableColumn();
        Number(FString::Format("{}", Timer.Count), EUITone::Muted);
        SUI::TableColumn();
        Number(FDeveloperTools::FormatMilliseconds(static_cast<float>(Timer.InclusiveMilliseconds)), EUITone::Normal);
        SUI::TableColumn();
        Number(FDeveloperTools::FormatMilliseconds(static_cast<float>(Timer.ExclusiveMilliseconds)), EUITone::Muted);
        SUI::TableColumn();
        Number(FDeveloperTools::FormatMilliseconds(static_cast<float>(Timer.InclusiveMilliseconds / static_cast<double>(Timer.Count))), EUITone::Muted);
        SUI::TableColumn();
        Number(FDeveloperTools::FormatMilliseconds(static_cast<float>(Timer.MaxMilliseconds)), Timer.MaxMilliseconds > FDeveloperTools::LongZoneMilliseconds ? EUITone::Error : EUITone::Muted);
    }
    SUI::EndTable();
}

FColor SDeveloperTools::GetSpeedColor(EFrameSpeed Speed)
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
