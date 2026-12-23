#include "Developer/OutputLog/UI/SOutputLogPanel.h"

#include "Developer/OutputLog/MOutputLogTool.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUILongList.h"

SOutputLogPanel::SOutputLogPanel(MOutputLogTool& InTool)
    : Tool(InTool)
{
}

void SOutputLogPanel::Draw()
{
    // The levels, the filter, Clear, and how many lines show
    static constexpr FStringView Levels[] = {"All", "Warnings", "Errors"};
    static constexpr FStringView LevelTips[] = {"All\nShows every line of the log.", "Warnings\nShows only warnings and errors.",
        "Errors\nShows only errors."};
    int32 Level = Tool.GetData().LevelFilter;
    if (SUI::Segmented("Level", Levels, Level, LevelTips))
    {
        Tool.SetLevel(Level);
        Width = 0.0f;
    }
    SUI::SameLine();
    const FString Count = Tool.GetCountText();
    const float EndWidth = SUI::GetButtonWidth("", EUIIcon::Trash) + SUI::MeasureText(Count, EUIFont::Small) + SUI::GetItemSpacing().X * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - EndWidth);
    FString Filter = Tool.GetData().Filter;
    if (SUI::SearchBox("Filter", Filter, "Filter"))
    {
        Tool.SetFilter(Filter);
        Width = 0.0f;
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Trash, "Clear the log"))
    {
        Tool.Clear();
        Width = 0.0f;
    }
    SUI::SameLine();
    SUI::TextInFont(Count, EUIFont::Small, EUITone::Faint);

    SUI::BeginLog("Lines", FVector2(0.0f, 0.0f), EUILog::Rows);
    const float Height = SUI::GetLogLineHeight();
    int32 First = 0;
    int32 InView = 0;
    SUILongList::FindRows(Height, First, InView);
    const FOutputLogView Log = Tool.GetLog(First, InView);
    int32 Row = 0;
    for (int32 Index = 0; Index < Log.Lines.Num(); ++Index)
    {
        // The rows out of view between two drawn ones are left empty
        SUILongList::LeaveRows(Log.Rows[Index] - Row, Height);
        Row = Log.Rows[Index] + 1;
        const FLogLine& Line = Log.Lines[Index];
        const EUITone Tone = Line.Level == ELogLevel::Error ? EUITone::Error : (Line.Level == ELogLevel::Warning ? EUITone::Warning : (Line.Level == ELogLevel::Verbose ? EUITone::Faint : EUITone::Normal));
        SUI::LogEntry(FString::Format("{:8.3f}", Line.Seconds), Line.Category, Line.Message, Tone);
    }
    SUILongList::LeaveRows(Log.Shown - Row, Height);
    SUILongList::KeepWidth(Width);
    SUI::EndLog(true);
}
