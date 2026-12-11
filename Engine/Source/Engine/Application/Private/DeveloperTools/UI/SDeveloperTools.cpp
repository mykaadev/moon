#include "DeveloperTools/UI/SDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/FApplicationPanels.h"
    #include "Application/MApplication.h"
    #include "Application/UI/SViewMenu.h"
    #include "DeveloperTools/Library/FDeveloperTools.h"
    #include "Input/MInput.h"
    #include "UI/MUIContext.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"

SDeveloperTools::SDeveloperTools(MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InConsoleKey)
    : Application(InApplication), Console(InApplication, InConsoleKey), InputPanel(InApplication), Insights(InApplication)
{
    Data.ToggleKey = InToggleKey;
}

TUniquePtr<SDeveloperTools> SDeveloperTools::Create(MApplication& Application, const FApplicationDesc& Desc)
{
    if (Desc.DeveloperTools == EDeveloperTools::None)
    {
        return nullptr;
    }

    // The overlay toggles with its key and draws its menu bar; docked panels always show
    const bool bOverlay = Desc.DeveloperTools == EDeveloperTools::Overlay;
    TUniquePtr<SDeveloperTools> Tools = MakeUnique<SDeveloperTools>(Application, bOverlay ? Desc.DeveloperKey : TOptional<EKey>(), Desc.ConsoleKey);
    Tools->Start();
    Application.GetUI().SetPanelsVisible(!bOverlay);
    return Tools;
}

void SDeveloperTools::Start()
{
    MUIPanelRegistry& Panels = Application.GetUI().GetPanels();
    Panels.Register({
        .Id = FApplicationPanels::Stats,
        .Title = "Stats",
        .Group = FUIPanelGroups::Debug,
        .MenuOrder = 10,
        .Icon = EUIIcon::Info,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        DrawStatsPanel();
    },
    });
    Panels.Register({
        .Id = FApplicationPanels::Output,
        .Title = "Output Log",
        .Group = FUIPanelGroups::Debug,
        .bMainSection = true,
        .MenuOrder = 40,
        .Icon = EUIIcon::Terminal,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        DrawLogPanel();
    },
    });
    Console.Start();
    InputPanel.Start();
    Insights.Start();
}

SDeveloperTools::~SDeveloperTools()
{
    Application.GetUI().GetPanels().Unregister(FApplicationPanels::Stats);
    Application.GetUI().GetPanels().Unregister(FApplicationPanels::Output);
    Console.Stop();
    InputPanel.Stop();
    Insights.Stop();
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
    Insights.Update();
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
        SUI::Separator();
        if (SUI::BeginMenu("Layout"))
        {
            SUI::LayoutMenuItems();
            SUI::EndMenu();
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("View"))
    {
        SViewMenu::DrawItems(Application);
        SUI::EndMenu();
    }
    SUI::Text(FString::Format("{} hides this", MInput::GetKeyName(Data.ToggleKey.GetValue())), EUITone::Faint);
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
    const float EndWidth = SUI::GetButtonWidth("", EUIIcon::Trash) + SUI::MeasureText(Count, EUIFont::Small) + SUI::GetItemSpacing().X * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - EndWidth);
    FString Filter = Data.LogFilter;
    if (SUI::SearchBox("Filter", Filter, "Filter"))
    {
        FDeveloperTools::SetLogFilter(Data, Filter);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Trash, "Clear the log"))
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

#endif
