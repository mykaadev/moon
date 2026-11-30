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

    FUI::Icon(EUIIcon::Moon, EUITone::Accent);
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

    FUI::BeginLog("Lines", {0.0f, 0.0f});
    for (const FLogLine& Line : Lines)
    {
        const bool bLevelShown = LogLevelFilter == 0 || (LogLevelFilter == 1 && Line.Level >= ELogLevel::Warning) || Line.Level == ELogLevel::Error;
        const FString Text = FString::Format("[{:8.3f}] {}: {}", Line.Seconds, Line.Category, Line.Message);
        if (!bLevelShown || (!LogFilter.IsEmpty() && !Text.Contains(LogFilter, ECaseSensitivity::Insensitive)))
        {
            continue;
        }
        const EUITone Tone = Line.Level == ELogLevel::Error ? EUITone::Error : (Line.Level == ELogLevel::Warning ? EUITone::Warning : (Line.Level == ELogLevel::Verbose ? EUITone::Faint : EUITone::Normal));
        FUI::LogLine(Text, Tone);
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
    if (FUI::Button(bRecording ? "Pause" : "Record", bRecording ? EUIButton::Secondary : EUIButton::Primary, bRecording ? EUIIcon::Pause : EUIIcon::Play))
    {
        FTrace::SetRecording(!bRecording);
        if (!bRecording)
        {
            SelectedFrameIndex = 0;
        }
    }
    FUI::Tooltip(bRecording ? "Stop keeping frames, to look at them." : "Keep frames again; the newest is shown.");
    FUI::SameLine();
    if (FUI::Button("Next hitch", EUIButton::Ghost, EUIIcon::ChevronRight))
    {
        for (int32 Index = 0; Index < Indices.Num(); ++Index)
        {
            if (Indices[Index] > Selected.Index && Milliseconds[Index] > Budget60Milliseconds)
            {
                SelectedFrameIndex = Indices[Index];
                FTrace::SetRecording(false);
                break;
            }
        }
    }
    FUI::Tooltip("Select the next frame slower than 16.7 ms.");
    FUI::SameLine();
    if (Selected.Index > 0)
    {
        FUI::Text(FString::Format("Frame {} · {:.2f} ms", Selected.Index, Selected.GetMilliseconds()), EUITone::Muted);
    }
    else
    {
        FUI::Text("No frames yet.", EUITone::Faint);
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
    const FUICanvas Canvas("FrameGraph", {FUI::GetAvailableSize().X, FUI::Scaled(72.0f)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Field, FUI::Scaled(3.0f));

    const float BarWidth = Size.X / static_cast<float>(GraphFrames);
    const float FirstX = Size.X - BarWidth * static_cast<float>(Milliseconds.Num());
    for (int32 Index = 0; Index < Milliseconds.Num(); ++Index)
    {
        const float Height = FMath::Min(Milliseconds[Index] / GraphTopMilliseconds, 1.0f) * (Size.Y - FUI::Scaled(4.0f));
        const float X = FirstX + BarWidth * static_cast<float>(Index);
        FColor Color = Milliseconds[Index] > Budget60Milliseconds ? FColor::FromHex(0xC24A55) : (Milliseconds[Index] > Budget120Milliseconds ? FColor::FromHex(0xB98A3E) : FColor::FromHex(0x4C7A5E));
        if (Indices[Index] == SelectedFrameIndex || (SelectedFrameIndex == 0 && Index == Milliseconds.Num() - 1))
        {
            Color = Colors.Accent;
        }
        Canvas.FillRect({X, Size.Y - Height}, {X + FMath::Max(BarWidth * 0.8f, 1.0f), Size.Y}, Color);
    }

    // Budget lines for 60 and 120 frames per second
    for (const float Budget : {Budget60Milliseconds, Budget120Milliseconds})
    {
        const float Y = Size.Y - Budget / GraphTopMilliseconds * (Size.Y - FUI::Scaled(4.0f));
        Canvas.Line({0.0f, Y}, {Size.X, Y}, Colors.TextFaint.WithAlpha(110));
        Canvas.Text({FUI::Scaled(4.0f), Y - FUI::Scaled(15.0f)}, FString::Format("{:.1f} ms", Budget), Colors.TextFaint);
    }

    if (Canvas.IsHovered() && !Milliseconds.IsEmpty())
    {
        const int32 Index = FMath::Clamp(static_cast<int32>((Canvas.GetMousePosition().X - FirstX) / BarWidth), 0, Milliseconds.Num() - 1);
        FUI::Tooltip(FString::Format("Frame {} · {:.2f} ms", Indices[Index], Milliseconds[Index]));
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
    const float LabelWidth = FUI::Scaled(84.0f);

    // One band per thread, one row per depth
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
    float Height = 0.0f;
    for (int32 Thread = 0; Thread <= MaxThread; ++Thread)
    {
        ThreadTop.Add(Height);
        Height += static_cast<float>(FMath::Max(RowsOfThread[Thread], 1)) * RowHeight + FUI::Scaled(6.0f);
    }

    const FUICanvas Canvas("Timeline", {FUI::GetAvailableSize().X, Height});
    const FVector2 Size = Canvas.GetSize();
    const double FrameNanoseconds = FMath::Max(static_cast<double>(Frame.EndNanoseconds - Frame.StartNanoseconds), 1.0);
    const float TrackWidth = Size.X - LabelWidth;

    for (int32 Thread = 0; Thread <= MaxThread; ++Thread)
    {
        const float Top = ThreadTop[Thread];
        const float Bottom = Thread < MaxThread ? ThreadTop[Thread + 1] : Size.Y;
        Canvas.FillRect({0.0f, Top}, {Size.X, Bottom}, Thread % 2 == 0 ? Colors.Panel : Colors.RowAlt);
        Canvas.Text({FUI::Scaled(6.0f), Top + FUI::Scaled(3.0f)}, Thread == 0 ? FString("Main") : FString::Format("Thread {}", Thread), Colors.TextMuted);
    }

    const FTraceZone* Hovered = nullptr;
    const FVector2 Mouse = Canvas.GetMousePosition();
    for (const FTraceZone& Zone : Frame.Zones)
    {
        const float X0 = LabelWidth + static_cast<float>(static_cast<double>(Zone.StartNanoseconds - Frame.StartNanoseconds) / FrameNanoseconds) * TrackWidth;
        const float X1 = LabelWidth + static_cast<float>(static_cast<double>(Zone.EndNanoseconds - Frame.StartNanoseconds) / FrameNanoseconds) * TrackWidth;
        const float Y0 = ThreadTop[Zone.Thread] + FUI::Scaled(3.0f) + static_cast<float>(Zone.Depth) * RowHeight;
        const FVector2 Min{X0, Y0};
        const FVector2 Max{FMath::Max(X1, X0 + 1.0f), Y0 + RowHeight - FUI::Scaled(2.0f)};

        const FStringView Name(Zone.Name);
        const bool bDimmed = !SelectedZoneName.IsEmpty() && Name != SelectedZoneName;
        Canvas.FillRect(Min, Max, bDimmed ? GetZoneColor(Name).WithAlpha(80) : GetZoneColor(Name), FUI::Scaled(2.0f));
        if (Name == SelectedZoneName)
        {
            Canvas.StrokeRect(Min, Max, Colors.Accent, FUI::Scaled(1.5f), FUI::Scaled(2.0f));
        }
        const float Milliseconds = static_cast<float>(Zone.EndNanoseconds - Zone.StartNanoseconds) / 1.0e6f;
        const FString Label = FString::Format("{}  {:.2f} ms", Name, Milliseconds);
        if (Max.X - Min.X > FUI::MeasureText(Name) + FUI::Scaled(10.0f))
        {
            Canvas.TextInBox({Min.X + FUI::Scaled(4.0f), Min.Y + FUI::Scaled(1.0f)}, {Max.X - FUI::Scaled(2.0f), Max.Y}, Label, Colors.Text);
        }
        if (Canvas.IsHovered() && Mouse.X >= Min.X && Mouse.X <= Max.X && Mouse.Y >= Min.Y && Mouse.Y <= Max.Y)
        {
            Hovered = &Zone;
        }
    }

    if (Hovered != nullptr)
    {
        const float Milliseconds = static_cast<float>(Hovered->EndNanoseconds - Hovered->StartNanoseconds) / 1.0e6f;
        FUI::Tooltip(FString::Format("{} · {:.3f} ms", Hovered->Name, Milliseconds));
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
    static constexpr FUIColumn Columns[] = {{"Timer"}, {"Count", 56.0f}, {"Inclusive", 84.0f}, {"Exclusive", 84.0f}, {"Average", 84.0f}, {"Max", 84.0f}};
    if (!FUI::BeginTable("Timers", Columns))
    {
        return;
    }
    for (const FTraceTimer& Timer : Frame.ComputeTimers())
    {
        FUI::TableRow();
        FUI::TableColumn();
        if (FUI::SelectableRow(Timer.Name, Timer.Name == SelectedZoneName))
        {
            SelectedZoneName = Timer.Name == SelectedZoneName ? FString() : FString(Timer.Name);
        }
        FUI::Text(Timer.Name);
        FUI::TableColumn();
        FUI::TextMono(FString::Format("{}", Timer.Count), EUITone::Muted);
        FUI::TableColumn();
        FUI::TextMono(FString::Format("{:.3f}", Timer.InclusiveMilliseconds));
        FUI::TableColumn();
        FUI::TextMono(FString::Format("{:.3f}", Timer.ExclusiveMilliseconds));
        FUI::TableColumn();
        FUI::TextMono(FString::Format("{:.3f}", Timer.InclusiveMilliseconds / static_cast<double>(Timer.Count)));
        FUI::TableColumn();
        FUI::TextMono(FString::Format("{:.3f}", Timer.MaxMilliseconds));
    }
    FUI::EndTable();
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
