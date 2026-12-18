#include "Developer/OutputLog/UI/SOutputLogPanel.h"

#include "Developer/OutputLog/Library/FOutputLog.h"
#include "Developer/OutputLog/MOutputLogTool.h"
#include "UI/Widgets/SUI.h"

SOutputLogPanel::SOutputLogPanel(MOutputLogTool& InTool)
    : Tool(InTool)
{
}

void SOutputLogPanel::Draw()
{
    const FOutputLogView Log = Tool.GetLog();

    // The levels, the filter, Clear, and how many lines show
    static constexpr FStringView Levels[] = {"All", "Warnings", "Errors"};
    static constexpr FStringView LevelTips[] = {"All\nShows every line of the log.", "Warnings\nShows only warnings and errors.",
        "Errors\nShows only errors."};
    int32 Level = Tool.GetData().LevelFilter;
    if (SUI::Segmented("Level", Levels, Level, LevelTips))
    {
        FOutputLog::SetLevel(Tool.GetData(), Level);
    }
    SUI::SameLine();
    const FString Count = FString::Format("{} of {} lines", Log.Shown.Num(), Log.Total);
    const float EndWidth = SUI::GetButtonWidth("", EUIIcon::Trash) + SUI::MeasureText(Count, EUIFont::Small) + SUI::GetItemSpacing().X * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - EndWidth);
    FString Filter = Tool.GetData().Filter;
    if (SUI::SearchBox("Filter", Filter, "Filter"))
    {
        FOutputLog::SetFilter(Tool.GetData(), Filter);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Trash, "Clear the log"))
    {
        Tool.Clear();
    }
    SUI::SameLine();
    SUI::TextInFont(Count, EUIFont::Small, EUITone::Faint);

    SUI::BeginLog("Lines", FVector2(0.0f, 0.0f), EUILog::Rows);
    for (const FLogLine& Line : Log.Shown)
    {
        const EUITone Tone = Line.Level == ELogLevel::Error ? EUITone::Error : (Line.Level == ELogLevel::Warning ? EUITone::Warning : (Line.Level == ELogLevel::Verbose ? EUITone::Faint : EUITone::Normal));
        SUI::LogEntry(FString::Format("{:8.3f}", Line.Seconds), Line.Category, Line.Message, Tone);
    }
    SUI::EndLog(true);
}
