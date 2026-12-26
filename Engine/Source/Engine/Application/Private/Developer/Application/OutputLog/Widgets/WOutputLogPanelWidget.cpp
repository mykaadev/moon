#include "Application/OutputLog/Widgets/WOutputLogPanelWidget.h"

#include "Application/OutputLog/Subsystems/SOutputLogToolSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUILongListWidget.h"

WOutputLogPanelWidget::WOutputLogPanelWidget(SOutputLogToolSubsystem& InTool)
    : Tool(InTool)
{
}

void WOutputLogPanelWidget::Draw()
{
    // The levels, the filter, Clear, and how many lines show
    static constexpr FStringView Levels[] = {"All", "Warnings", "Errors"};
    static constexpr FStringView LevelTips[] = {"All\nShows every line of the log.", "Warnings\nShows only warnings and errors.",
        "Errors\nShows only errors."};
    int32 Level = Tool.GetData().LevelFilter;
    if (LUILibrary::Segmented("Level", Levels, Level, LevelTips))
    {
        Tool.SetLevel(Level);
        Width = 0.0f;
    }
    LUILibrary::SameLine();
    const FString Count = Tool.GetCountText();
    const float EndWidth = LUILibrary::GetButtonWidth("", EUIIcon::Trash) + LUILibrary::MeasureText(Count, EUIFont::Small) + LUILibrary::GetItemSpacing().X * 2.0f;
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - EndWidth);
    FString Filter = Tool.GetData().Filter;
    if (LUILibrary::SearchBox("Filter", Filter, "Filter"))
    {
        Tool.SetFilter(Filter);
        Width = 0.0f;
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Trash, "Clear the log"))
    {
        Tool.Clear();
        Width = 0.0f;
    }
    LUILibrary::SameLine();
    LUILibrary::TextInFont(Count, EUIFont::Small, EUITone::Faint);

    LUILibrary::BeginLog("Lines", FVector2(0.0f, 0.0f), EUILog::Rows);
    const float Height = LUILibrary::GetLogLineHeight();
    int32 First = 0;
    int32 InView = 0;
    WUILongListWidget::FindRows(Height, First, InView);
    const FOutputLogView Log = Tool.GetLog(First, InView);
    int32 Row = 0;
    for (int32 Index = 0; Index < Log.Lines.Num(); ++Index)
    {
        // The rows out of view between two drawn ones are left empty
        WUILongListWidget::LeaveRows(Log.Rows[Index] - Row, Height);
        Row = Log.Rows[Index] + 1;
        const FLogLine& Line = Log.Lines[Index];
        const EUITone Tone = Line.Level == ELogLevel::Error ? EUITone::Error : (Line.Level == ELogLevel::Warning ? EUITone::Warning : (Line.Level == ELogLevel::Verbose ? EUITone::Faint : EUITone::Normal));
        LUILibrary::LogEntry(FString::Format("{:8.3f}", Line.Seconds), Line.Category, Line.Message, Tone);
    }
    WUILongListWidget::LeaveRows(Log.Shown - Row, Height);
    WUILongListWidget::KeepWidth(Width);
    LUILibrary::EndLog(true);
}
