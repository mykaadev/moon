#include "Application/DeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Application.h"
    #include "Rendering/Renderer.h"
    #include "UI/UI.h"
    #include "UI/UIContext.h"

// Ids of the engine's panels
static constexpr FStringView StatsPanelId = "Debug.Stats";
static constexpr FStringView LogPanelId = "Debug.Log";

MDeveloperTools::MDeveloperTools(MApplication& InApplication, EKey InToggleKey)
    : Application(InApplication), ToggleKey(InToggleKey)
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
        .Title = "Log",
        .Group = "Debug",
        .Icon = EUIIcon::Terminal,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawLogPanel();
        },
    });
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
        FUI::Separator();
        if (FUI::MenuItem("Reset Layout"))
        {
            UI.ResetLayout();
        }
        FUI::EndMenu();
    }
    if (FUI::BeginMenu("View"))
    {
        const FUIStyle& Style = UI.GetStyle();
        if (FUI::MenuItem("Compact", "", Style.Density == EUIDensity::Compact))
        {
            UI.SetStyle(FUIStyle::Make(EUIDensity::Compact, Style.Scale));
        }
        if (FUI::MenuItem("Comfortable", "", Style.Density == EUIDensity::Comfortable))
        {
            UI.SetStyle(FUIStyle::Make(EUIDensity::Comfortable, Style.Scale));
        }
        FUI::Separator();
        static constexpr float Scales[] = {1.0f, 1.25f, 1.5f};
        for (const float Scale : Scales)
        {
            if (FUI::MenuItem(FString::Format("UI scale {:.0f}%", Scale * 100.0f), "", FMath::IsNearlyEqual(Style.Scale, Scale)))
            {
                UI.SetStyle(FUIStyle::Make(Style.Density, Scale));
            }
        }
        FUI::EndMenu();
    }
    FUI::Text(FString::Format("{} hides this", MInput::GetKeyName(ToggleKey)), EUITone::Faint);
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

#endif
