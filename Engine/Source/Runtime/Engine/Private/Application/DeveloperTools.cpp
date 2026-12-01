#include "Application/DeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Application.h"
    #include "Rendering/Renderer.h"
    #include "UI/UI.h"
    #include "UI/UICanvas.h"
    #include "UI/UIContext.h"

// Ids of the engine's panels
static constexpr FStringView StatsPanelId = "Debug.Stats";
static constexpr FStringView LogPanelId = "Debug.Output";
static constexpr FStringView InsightsPanelId = "Debug.Insights";

MDeveloperTools::MDeveloperTools(MApplication& InApplication, EKey InToggleKey, TOptional<EKey> InConsoleKey)
    : Application(InApplication), ToggleKey(InToggleKey), Console(InApplication, InConsoleKey), InputPanel(InApplication)
{
}

MDeveloperTools::~MDeveloperTools()
{
    ENGINE_CHECKF(!bStarted, "Call Stop before destroying the developer tools.");
}

void MDeveloperTools::OnLogLine(const FLogLine& Line)
{
    const FScopeLock Lock(LogMutex);
    if (LogLines.Num() >= MaxLogLines)
    {
        LogLines.RemoveAt(0);
    }
    LogLines.Add(Line);
}

void MDeveloperTools::Start()
{
    FLog::AddListener(*this);

    FUIPanelRegistry& Panels = Application.GetUI().GetPanels();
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
    bStarted = true;
}

void MDeveloperTools::Stop()
{
    if (!bStarted)
    {
        return;
    }
    FLog::RemoveListener(*this);
    Application.GetUI().GetPanels().Unregister(StatsPanelId);
    Application.GetUI().GetPanels().Unregister(LogPanelId);
    Application.GetUI().GetPanels().Unregister(InsightsPanelId);
    Console.Stop();
    InputPanel.Stop();
    bStarted = false;
}

void MDeveloperTools::Update()
{
    MUIContext& UI = Application.GetUI();
    if (Application.GetInput().WasKeyPressed(ToggleKey))
    {
        UI.SetPanelsVisible(!UI.ArePanelsVisible());
    }
    if (UI.ArePanelsVisible())
    {
        DrawMenuBar();
    }
    Console.Update();
    InputPanel.Update();
}

void MDeveloperTools::DrawMenuBar()
{
    MUIContext& UI = Application.GetUI();
    if (!FUI::BeginMainMenuBar())
    {
        return;
    }

    FUI::MenuBarBrand("Moon");
    if (FUI::BeginMenu("Window"))
    {
        FUI::PanelMenuItems();
        FUI::LayoutMenuItems();
        FUI::EndMenu();
    }
    if (FUI::BeginMenu("View"))
    {
        const FUIStyle& Style = UI.GetStyle();
        if (FUI::MenuItem("Compact", "", Style.Density == EUIDensity::Compact))
        {
            SetUserSetting("ui.Density", "Compact");
        }
        if (FUI::MenuItem("Comfortable", "", Style.Density == EUIDensity::Comfortable))
        {
            SetUserSetting("ui.Density", "Comfortable");
        }
        FUI::Separator();
        static constexpr float Scales[] = {1.0f, 1.25f, 1.5f};
        for (const float Scale : Scales)
        {
            if (FUI::MenuItem(FString::Format("UI scale {:.0f}%", Scale * 100.0f), "", FMath::IsNearlyEqual(Style.Scale, Scale)))
            {
                SetUserSetting("ui.Scale", FString::Format("{}", Scale));
            }
        }
        FUI::EndMenu();
    }
    FUI::Text(FString::Format("{} hides this", MInput::GetKeyName(ToggleKey)), EUITone::Faint);
    FUI::LayoutStatus();
    FUI::EndMainMenuBar();
}

void MDeveloperTools::DrawStatsPanel()
{
    #if ENGINE_BUILD_DEBUG
    static constexpr FStringView BuildName = "Debug";
    #else
    static constexpr FStringView BuildName = "Development";
    #endif

    if (!FUI::BeginProperties("Stats"))
    {
        return;
    }
    const float FrameRate = Application.GetFrameRate();
    const FVector2 OutputSize = Application.GetRenderer().GetOutputSize();
    FUI::Property("Frame rate");
    FUI::Text(FrameRate > 0.0f ? FString::Format("{:.0f} fps", FrameRate) : FString("measuring..."));
    FUI::Property("Frame time");
    FUI::Text(FrameRate > 0.0f ? FString::Format("{:.2f} ms", 1000.0f / FrameRate) : FString("-"));
    FUI::Property("Frames");
    FUI::TextMono(FString::Format("{}", Application.GetFrameCount()));
    FUI::Property("Fixed step");
    FUI::Text(FString::Format("{:.0f} Hz", 1.0f / Application.GetFixedDeltaTime()));
    FUI::Property("Window");
    FUI::Text(FString::Format("{:.0f} x {:.0f} px", OutputSize.X, OutputSize.Y));
    FUI::Property("UI scale");
    FUI::Text(FString::Format("{:.2f}", Application.GetUI().GetScale()));
    FUI::Property("Build");
    FUI::Text(BuildName);
    FUI::EndProperties();
}

void MDeveloperTools::DrawLogPanel()
{
    static constexpr FStringView Levels[] = {"All", "Warnings", "Errors"};
    (void)FUI::Segmented("Level", Levels, LogLevelFilter);
    FUI::SameLine();
    const float ClearWidth = FUI::GetButtonWidth("", EUIIcon::Delete) + FUI::GetItemSpacing().X;
    FUI::SetNextWidth(FUI::GetAvailableSize().X - ClearWidth);
    (void)FUI::SearchBox("Filter", LogFilter, "Filter");
    FUI::SameLine();
    const bool bClear = FUI::IconButton(EUIIcon::Delete, "Clear the log");

    TArray<FLogLine> Lines;
    {
        const FScopeLock Lock(LogMutex);
        if (bClear)
        {
            LogLines.Clear();
        }
        Lines = LogLines;
    }

    FUI::BeginLog("Lines", {0.0f, 0.0f}, EUILog::Rows);
    for (const FLogLine& Line : Lines)
    {
        const bool bLevelShown = LogLevelFilter == 0 || (LogLevelFilter == 1 && Line.Level >= ELogLevel::Warning) || Line.Level == ELogLevel::Error;
        const bool bTextShown = LogFilter.IsEmpty() || Line.Category.Contains(LogFilter, ECaseSensitivity::Insensitive) || Line.Message.Contains(LogFilter, ECaseSensitivity::Insensitive);
        if (!bLevelShown || !bTextShown)
        {
            continue;
        }
        const EUITone Tone = Line.Level == ELogLevel::Error ? EUITone::Error : (Line.Level == ELogLevel::Warning ? EUITone::Warning : (Line.Level == ELogLevel::Verbose ? EUITone::Faint : EUITone::Normal));
        FUI::LogEntry(FString::Format("{:8.3f}", Line.Seconds), Line.Category, Line.Message, Tone);
    }
    FUI::EndLog(true);
}

void MDeveloperTools::DrawInsightsPanel()
{
    // Copy what the panel needs, so the trace is locked only briefly
    TArray<float> Milliseconds;
    TArray<uint64> Indices;
    FTraceFrame Selected;
    FTrace::ReadFrames([this, &Milliseconds, &Indices, &Selected](TArrayView<const FTraceFrame> Frames)
        {
        const int32 First = FMath::Max(0, Frames.Num() - GraphFrames);
        for (int32 Index = First; Index < Frames.Num(); ++Index)
        {
            Milliseconds.Add(static_cast<float>(Frames[Index].GetMilliseconds()));
            Indices.Add(Frames[Index].Index);
        }
        for (const FTraceFrame& Frame : Frames)
        {
            if (Frame.Index == SelectedFrameIndex)
            {
                Selected = Frame;
            }
        }
        if (Selected.Index == 0 && !Frames.IsEmpty())
        {
            Selected = Frames[Frames.Num() - 1];
        } });

    const bool bRecording = FTrace::IsRecording();
    if (FUI::Button(bRecording ? "Stop recording" : "Record", bRecording ? EUIButton::Alert : EUIButton::Outline, bRecording ? EUIIcon::Stop : EUIIcon::None))
    {
        FTrace::SetRecording(!bRecording);
        if (!bRecording)
        {
            SelectedFrameIndex = 0;
        }
    }
    FUI::Tooltip(bRecording ? "Stop keeping frames, to look at them." : "Keep frames again; the newest is shown.");
    FUI::SameLine();
    if (Selected.Index > 0)
    {
        FUI::Text(FString::Format("Frame {} \xC2\xB7 {:.2f} ms", Selected.Index, Selected.GetMilliseconds()), EUITone::Muted);
    }
    else
    {
        FUI::Text("No frames yet.", EUITone::Faint);
    }

    // The next frame slower than the 60 fps budget, starting again from the first at the end
    static constexpr FStringView NextHitchLabel = "Next hitch \xE2\x80\xBA";
    FUI::SameLine();
    FUI::AlignRight(FUI::GetButtonWidth(NextHitchLabel));
    if (FUI::Button(NextHitchLabel, EUIButton::Alert))
    {
        TOptional<uint64> Next;
        TOptional<uint64> First;
        for (int32 Index = 0; Index < Indices.Num(); ++Index)
        {
            if (Milliseconds[Index] <= Budget60Milliseconds)
            {
                continue;
            }
            First = First.IsSet() ? First : TOptional<uint64>(Indices[Index]);
            if (!Next.IsSet() && Indices[Index] > Selected.Index)
            {
                Next = Indices[Index];
            }
        }
        if (const TOptional<uint64> Hitch = Next.IsSet() ? Next : First; Hitch.IsSet())
        {
            SelectedFrameIndex = Hitch.GetValue();
            FTrace::SetRecording(false);
        }
    }
    FUI::Tooltip("Select the next frame slower than 16.7 ms.");
    if (Selected.Index == 0)
    {
        return;
    }

    DrawFrameGraph(Milliseconds, Indices);
    FUI::Space(4.0f);
    DrawTimeline(Selected);
    FUI::Space(4.0f);
    DrawTimers(Selected);
}

void MDeveloperTools::DrawFrameGraph(TArrayView<const float> Milliseconds, TArrayView<const uint64> Indices)
{
    const FUIColors& Colors = FUI::GetStyle().Colors;
    const FColor Fast = FColor::FromHex(0x4C7A5E);
    const FColor OverBudget = FColor::FromHex(0xB98A3E);
    const FColor Hitch = FColor::FromHex(0xC24A55);

    // The header: the name, the count and the legend
    {
        const FUICanvas Header("FrameHeader", {FUI::GetAvailableSize().X, FUI::Scaled(24.0f)});
        const FVector2 Size = Header.GetSize();
        Header.FillRect(FVector2::Zero(), Size, Colors.PanelHeader);
        const float TextTop = (Size.Y - FUI::GetLineHeight(EUIFont::Text)) * 0.5f;
        float X = FUI::Scaled(10.0f);
        {
            const FUIFontScope Strong(EUIFont::Strong);
            Header.Text({X, TextTop}, "Frames", Colors.Text);
            X += FUI::MeasureText("Frames", EUIFont::Strong) + FUI::Scaled(10.0f);
        }
        Header.Text({X, TextTop}, FString::Format("{} frames \xC2\xB7 click a bar", Milliseconds.Num()), Colors.TextFaint);

        struct FLegend
        {
            FColor Color;
            FStringView Label;
        };
        const FLegend Legend[] = {{Fast, "under 8.3 ms"}, {OverBudget, "over budget"}, {Hitch, "hitch over 16.7 ms"}};
        float Right = Size.X - FUI::Scaled(10.0f);
        for (int32 Index = 2; Index >= 0; --Index)
        {
            const float LabelWidth = FUI::MeasureText(Legend[Index].Label);
            Header.Text({Right - LabelWidth, TextTop}, Legend[Index].Label, Colors.TextFaint);
            const float Swatch = FUI::Scaled(8.0f);
            const float SwatchLeft = Right - LabelWidth - FUI::Scaled(4.0f) - Swatch;
            Header.FillRect({SwatchLeft, (Size.Y - Swatch) * 0.5f}, {SwatchLeft + Swatch, (Size.Y + Swatch) * 0.5f}, Legend[Index].Color);
            Right = SwatchLeft - FUI::Scaled(10.0f);
        }
    }

    const FUICanvas Canvas("FrameGraph", {FUI::GetAvailableSize().X, FUI::Scaled(104.0f)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Field);
    const float BarsHeight = Size.Y - FUI::Scaled(8.0f);

    const float BarWidth = Size.X / static_cast<float>(GraphFrames);
    const float FirstX = Size.X - BarWidth * static_cast<float>(Milliseconds.Num());
    for (int32 Index = 0; Index < Milliseconds.Num(); ++Index)
    {
        const float Height = FMath::Min(Milliseconds[Index] / GraphTopMilliseconds, 1.0f) * BarsHeight;
        const float X = FirstX + BarWidth * static_cast<float>(Index);
        FColor Color = Milliseconds[Index] > Budget60Milliseconds ? Hitch : (Milliseconds[Index] > Budget120Milliseconds ? OverBudget : Fast);
        if (Indices[Index] == SelectedFrameIndex || (SelectedFrameIndex == 0 && Index == Milliseconds.Num() - 1))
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
    const FBudget Budgets[] = {{Budget60Milliseconds, "16.7 ms \xC2\xB7 60 fps", Colors.Error}, {Budget120Milliseconds, "8.3 ms \xC2\xB7 120 fps", Colors.Warning}};
    const FUIFontScope Small(EUIFont::MonoSmall);
    for (const FBudget& Budget : Budgets)
    {
        const float Y = Size.Y - Budget.Milliseconds / GraphTopMilliseconds * BarsHeight;
        Canvas.DashedLine({0.0f, Y}, {Size.X, Y}, Budget.Color.WithAlpha(120), FUI::Scaled(4.0f), FUI::Scaled(3.0f));
        const float LabelWidth = FUI::MeasureText(Budget.Label, EUIFont::MonoSmall);
        Canvas.Text({Size.X - LabelWidth - FUI::Scaled(6.0f), Y - FUI::GetLineHeight(EUIFont::MonoSmall)}, Budget.Label, Budget.Color);
    }

    if (Canvas.IsHovered() && !Milliseconds.IsEmpty())
    {
        const int32 Index = FMath::Clamp(static_cast<int32>((Canvas.GetMousePosition().X - FirstX) / BarWidth), 0, Milliseconds.Num() - 1);
        FUI::Tooltip(FString::Format("Frame {} \xC2\xB7 {:.2f} ms", Indices[Index], Milliseconds[Index]));
        if (Canvas.WasClicked())
        {
            SelectedFrameIndex = Indices[Index];
            FTrace::SetRecording(false);
        }
    }
}

void MDeveloperTools::DrawTimeline(const FTraceFrame& Frame)
{
    const FUIColors& Colors = FUI::GetStyle().Colors;
    const float RowHeight = FUI::Scaled(19.0f);
    const float ZoneHeight = FUI::Scaled(17.0f);
    const float LabelWidth = FUI::Scaled(110.0f);
    const float RulerHeight = FUI::Scaled(22.0f);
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
        Height += FMath::Max(static_cast<float>(FMath::Max(RowsOfThread[Thread], 1)) * RowHeight + FUI::Scaled(8.0f), FUI::Scaled(40.0f));
    }

    const FUICanvas Canvas("Timeline", {FUI::GetAvailableSize().X, Height});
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
        const FUIFontScope Strong(EUIFont::Strong);
        Canvas.Text({FUI::Scaled(10.0f), (RulerHeight - FUI::GetLineHeight(EUIFont::Strong)) * 0.5f}, FString::Format("Frame {}", Frame.Index), Colors.Text);
    }
    const double Step = FrameMilliseconds > 16.0 ? 2.0 : (FrameMilliseconds > 8.0 ? 1.0 : (FrameMilliseconds > 3.0 ? 0.5 : (FrameMilliseconds > 1.5 ? 0.25 : 0.1)));
    {
        const FUIFontScope Small(EUIFont::MonoSmall);
        for (double Tick = Step; Tick < FrameMilliseconds; Tick += Step)
        {
            const float X = LabelWidth + static_cast<float>(Tick / FrameMilliseconds) * TrackWidth;
            Canvas.Line({X, FUI::Scaled(4.0f)}, {X, RulerHeight - FUI::Scaled(4.0f)}, Colors.Line);
            Canvas.Text({X + FUI::Scaled(3.0f), FUI::Scaled(4.0f)}, FString::Format("{:g} ms", FMath::Round(static_cast<float>(Tick) * 100.0f) / 100.0f), Colors.TextFaint);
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
            const FUIFontScope Strong(EUIFont::Strong);
            Canvas.Text({FUI::Scaled(10.0f), Top + FUI::Scaled(5.0f)}, Thread == 0 ? FString("Main thread") : FString::Format("Thread {}", Thread), Colors.Text);
        }
        const FUIFontScope Small(EUIFont::Small);
        Canvas.Text({FUI::Scaled(10.0f), Top + FUI::Scaled(5.0f) + FUI::GetLineHeight(EUIFont::Strong)}, Thread == 0 ? "game + render" : "worker", Colors.TextFaint);
    }

    const FTraceZone* Hovered = nullptr;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FUIFontScope Small(EUIFont::Small);
    for (const FTraceZone& Zone : Frame.Zones)
    {
        const float X0 = ToX(Zone.StartNanoseconds);
        const float X1 = ToX(Zone.EndNanoseconds);
        const float Y0 = ThreadTop[Zone.Thread] + FUI::Scaled(4.0f) + static_cast<float>(Zone.Depth) * RowHeight;
        const FVector2 Min{X0, Y0};
        const FVector2 Max{FMath::Max(X1, X0 + 1.0f), Y0 + ZoneHeight};

        const FStringView Name(Zone.Name);
        const bool bDimmed = !SelectedZoneName.IsEmpty() && Name != SelectedZoneName;
        Canvas.FillRect(Min, Max, bDimmed ? GetZoneColor(Name).WithAlpha(80) : GetZoneColor(Name), FUI::Scaled(2.0f));
        if (Name == SelectedZoneName)
        {
            Canvas.StrokeRect(Min, Max, Colors.Accent, FUI::Scaled(1.5f), FUI::Scaled(2.0f));
        }

        // The label shows only when all of it fits: the name alone, or the name and the time
        const float Milliseconds = static_cast<float>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6f;
        const FString Label = FString::Format("{}  {}", Name, FormatMilliseconds(Milliseconds));
        const float Room = Max.X - Min.X - FUI::Scaled(8.0f);
        const FVector2 TextPosition{Min.X + FUI::Scaled(4.0f), Min.Y + (ZoneHeight - FUI::GetLineHeight(EUIFont::Small)) * 0.5f};
        if (FUI::MeasureText(Label, EUIFont::Small) <= Room)
        {
            Canvas.Text(TextPosition, Label, Colors.Text);
        }
        else if (FUI::MeasureText(Name, EUIFont::Small) <= Room)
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
        FUI::Tooltip(FString::Format("{} \xC2\xB7 {}", Hovered->Name, FormatMilliseconds(Milliseconds)));
        if (Canvas.WasClicked())
        {
            SelectedZoneName = FString(Hovered->Name);
        }
    }
    else if (Canvas.WasClicked())
    {
        SelectedZoneName.Clear();
    }
}

void MDeveloperTools::DrawTimers(const FTraceFrame& Frame)
{
    static constexpr FUIColumn Columns[] = {{"Timer"}, {"Count", 70.0f}, {"Inclusive", 90.0f}, {"Exclusive", 90.0f}, {"Average", 80.0f}, {"Max", 80.0f}};
    if (!FUI::BeginTable("Timers", Columns))
    {
        return;
    }

    // Numbers line up on the right, in the monospace font
    const auto Number = [](FStringView Text, EUITone Tone)
    {
        FUI::AlignRight(FUI::MeasureText(Text, EUIFont::Mono));
        FUI::TextMono(Text, Tone);
    };
    for (const FTraceTimer& Timer : Frame.ComputeTimers())
    {
        FUI::TableRow();
        FUI::TableColumn();
        if (FUI::SelectableRow(Timer.Name, Timer.Name == SelectedZoneName))
        {
            SelectedZoneName = Timer.Name == SelectedZoneName ? FString() : FString(Timer.Name);
        }
        FUI::Swatch(GetZoneColor(Timer.Name));
        FUI::SameLine(6.0f);
        FUI::Text(Timer.Name);
        FUI::TableColumn();
        Number(FString::Format("{}", Timer.Count), EUITone::Muted);
        FUI::TableColumn();
        Number(FormatMilliseconds(static_cast<float>(Timer.InclusiveMilliseconds)), EUITone::Normal);
        FUI::TableColumn();
        Number(FormatMilliseconds(static_cast<float>(Timer.ExclusiveMilliseconds)), EUITone::Muted);
        FUI::TableColumn();
        Number(FormatMilliseconds(static_cast<float>(Timer.InclusiveMilliseconds / static_cast<double>(Timer.Count))), EUITone::Muted);
        FUI::TableColumn();
        Number(FormatMilliseconds(static_cast<float>(Timer.MaxMilliseconds)), Timer.MaxMilliseconds > LongZoneMilliseconds ? EUITone::Error : EUITone::Muted);
    }
    FUI::EndTable();
}

FString MDeveloperTools::FormatMilliseconds(float Milliseconds)
{
    if (Milliseconds < 1.0f)
    {
        return FString::Format("{:.0f} \xC2\xB5s", Milliseconds * 1000.0f);
    }
    return FString::Format("{:.2f} ms", Milliseconds);
}

FColor MDeveloperTools::GetZoneColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x35567F, 0x3E6F54, 0x76592A, 0x5E4785, 0x4E5868, 0x874550, 0x3F6286, 0x57507F};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 8]);
}

void MDeveloperTools::SetUserSetting(FStringView Name, FStringView Value)
{
    MSettings& Settings = Application.GetSettings();
    if (const TResult<void> Set = Settings.SetValue(Name, Value, ESettingLayer::User); Set.IsError())
    {
        Application.GetUI().Notify(EUINotify::Error, Set.GetError().Message);
        return;
    }

    // Automated runs have no user file, and keep the change for this run only
    if (Settings.GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = Settings.SaveFile(ESettingLayer::User); Saved.IsError())
    {
        Application.GetUI().Notify(EUINotify::Error, Saved.GetError().Message);
    }
}

#endif
