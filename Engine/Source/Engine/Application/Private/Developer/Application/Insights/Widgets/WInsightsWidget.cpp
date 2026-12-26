#include "Application/Insights/Widgets/WInsightsWidget.h"

#include "Application/Insights/Libraries/LInsightsLibrary.h"
#include "Application/Insights/Libraries/LInsightsStatsLibrary.h"
#include "Application/Insights/Widgets/WInsightsFramesWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

void WInsightsWidget::Draw(FInsightsData& Data, MWindow& Window, double Now)
{
    LInsightsLibrary::MarkPanelDrawn(Data);
    DrawToolbar(Data, Window);

    // Lays out sessions, frames and details; a narrow panel drops sessions, then details
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float Spacing = LUILibrary::GetItemSpacing().X;
    const float MinCenter = LUILibrary::Scaled(420.0f);
    float Left = LUILibrary::Scaled(210.0f);
    float Right = LUILibrary::Scaled(280.0f);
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
        DrawSessions(Data, Now, Left, Room.Y);
        LUILibrary::SameLine();
    }
    WInsightsFramesWidget::Draw(Data, Room.X - Left - Right - (Left > 0.0f ? Spacing : 0.0f) - (Right > 0.0f ? Spacing : 0.0f), Room.Y);
    if (Right > 0.0f)
    {
        LUILibrary::SameLine();
        DrawDetails(Data, Right, Room.Y);
    }
}

void WInsightsWidget::DrawToolbar(FInsightsData& Data, MWindow& Window)
{
    LUILibrary::Tag(LInsightsLibrary::GetShownName(Data), EUITone::Accent);
    LUILibrary::SameLine();
    const bool bCanFollow = LInsightsLibrary::CanFollow(Data);
    const FStringView Status = !bCanFollow ? FStringView("saved trace") : (!Data.bFollowing ? FStringView("paused") : (Data.bShownLive ? FStringView("live") : FStringView("recording")));
    LUILibrary::TextInFont(Status, EUIFont::MonoSmall, Data.bFollowing ? EUITone::Ok : EUITone::Faint);
    LUILibrary::SameLine(12.0f);
    const bool bStopLabel = bCanFollow && Data.bFollowing;
    if (LUILibrary::Button(bStopLabel ? "Stop Recording" : "Record", bStopLabel ? EUIButton::Alert : EUIButton::Outline, bStopLabel ? EUIIcon::Square : EUIIcon::None))
    {
        LInsightsLibrary::ToggleFollowing(Data);
    }
    LUILibrary::Tooltip(bCanFollow ? (bStopLabel ? "Stop taking new frames, to look at them." : "Take new frames again; the newest is shown.") : "Leave the file and show this program's frames again.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Open Trace\xE2\x80\xA6", EUIButton::Outline, EUIIcon::FolderOpen))
    {
        LInsightsLibrary::OpenTraceDialog(Data, Window);
    }
    LUILibrary::Tooltip("Show an .mtrace file (trace.open)");
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Save, "Save the shown frames as an .mtrace file in the traces folder (trace.save)", EUIButton::Outline))
    {
        const TResult<FString> Saved = LInsightsLibrary::SaveTrace(Data);
        LUILibrary::Notify(Saved.IsOk() ? EUINotify::Success : EUINotify::Error, Saved.IsOk() ? FString::Format("Saved {}", Saved.GetValue()) : Saved.GetError().Message);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::ExternalLink, "Write the shown frames as a Chrome trace, for chrome://tracing and Perfetto (trace.export)", EUIButton::Outline))
    {
        const TResult<FString> Exported = LInsightsLibrary::ExportTrace(Data);
        LUILibrary::Notify(Exported.IsOk() ? EUINotify::Success : EUINotify::Error, Exported.IsOk() ? FString::Format("Exported {}", Exported.GetValue()) : Exported.GetError().Message);
    }
    LUILibrary::SameLine(16.0f);
    DrawWindowButtons(Data);
}

void WInsightsWidget::DrawWindowButtons(FInsightsData& Data)
{
    if (LUILibrary::ToolButton("\xE2\x88\x92", EUIIcon::None, EUITone::Muted, LUILibrary::GetFieldHeight()))
    {
        LInsightsLibrary::Zoom(Data, 0.5);
    }
    LUILibrary::Tooltip("Zoom out (Ctrl and the mouse wheel over the timeline)");
    LUILibrary::SameLine();
    if (LUILibrary::ToolButton("+", EUIIcon::None, EUITone::Muted, LUILibrary::GetFieldHeight()))
    {
        LInsightsLibrary::Zoom(Data, 2.0);
    }
    LUILibrary::Tooltip("Zoom in, on the selected zone when there is one");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Fit Frame", EUIButton::Outline))
    {
        LInsightsLibrary::FitFrame(Data);
    }
    LUILibrary::SameLine();
    if (LUILibrary::ToolButton("\xE2\x97\x80", EUIIcon::None, EUITone::Muted, LUILibrary::GetFieldHeight()))
    {
        LInsightsLibrary::Pan(Data, -1);
    }
    LUILibrary::Tooltip("Earlier");
    LUILibrary::SameLine();
    if (LUILibrary::ToolButton("\xE2\x96\xB6", EUIIcon::None, EUITone::Muted, LUILibrary::GetFieldHeight()))
    {
        LInsightsLibrary::Pan(Data, 1);
    }
    LUILibrary::Tooltip("Later");
    if (const FTraceFrame* const Frame = LInsightsLibrary::GetSelectedFrame(Data))
    {
        const FInsightsWindow Window = LInsightsLibrary::GetWindow(Data, *Frame);
        LUILibrary::SameLine();
        LUILibrary::TextInFont(FString::Format("{} \xE2\x80\x93 {} \xC2\xB7 {:g}\xC3\x97", LInsightsStatsLibrary::FormatMilliseconds(Window.Start), LInsightsStatsLibrary::FormatMilliseconds(Window.End), Data.Zoom), EUIFont::MonoSmall, EUITone::Muted);
    }

    static constexpr FStringView NextHitchLabel = "Next Hitch \xE2\x80\xBA";
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth(NextHitchLabel));
    if (LUILibrary::Button(NextHitchLabel, EUIButton::Alert))
    {
        LInsightsLibrary::SelectNextHitch(Data);
    }
    LUILibrary::Tooltip("Select the next frame slower than 16.7 ms.");
}

void WInsightsWidget::DrawSessions(FInsightsData& Data, double Now, float Width, float Height)
{
    LUILibrary::BeginRegion("Sessions", FVector2(Width, Height), true);
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    LUILibrary::SectionLabel("Sessions");
    const TArray<FInsightsSession> Sessions = LInsightsLibrary::GetSessions(Data, Now);
    for (int32 Index = 0; Index < Sessions.Num(); ++Index)
    {
        const FInsightsSession& Session = Sessions[Index];
        const WUICanvasWidget Row(FString::Format("Session.{}", Index), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(36.0f)));
        const FVector2 Size = Row.GetSize();
        const FColor Fill = Session.bShown ? Colors.Accent.WithAlpha(46) : (Row.IsHovered() ? Colors.Hover : (Index % 2 == 0 ? Colors.Panel : Colors.RowAlt));
        Row.FillRect(FVector2::Zero(), Size, Fill);
        const bool bRunning = Session.Type == EInsightsSessionType::ThisProgram || Session.Type == EInsightsSessionType::Live;
        Row.FillCircle(FVector2(LUILibrary::Scaled(10.0f), LUILibrary::Scaled(12.0f)), LUILibrary::Scaled(3.0f), bRunning ? Colors.Ok : Colors.TextFaint);
        Row.TextInBox(FVector2(LUILibrary::Scaled(20.0f), LUILibrary::Scaled(4.0f)),
            FVector2(Size.X - LUILibrary::Scaled(4.0f), LUILibrary::Scaled(20.0f)), Session.Name, Colors.Text);
        {
            const MUIFontScope Small(EUIFont::MonoSmall);
            Row.TextInBox(FVector2(LUILibrary::Scaled(20.0f), LUILibrary::Scaled(19.0f)),
                FVector2(Size.X - LUILibrary::Scaled(4.0f), Size.Y), Session.Detail,
                Session.Type == EInsightsSessionType::Live ? Colors.Ok : Colors.TextFaint);
        }
        if (Row.IsHovered() && !Session.Path.IsEmpty())
        {
            LUILibrary::Tooltip(Session.Path);
        }
        if (Row.WasClicked())
        {
            if (const TResult<void> Shown = LInsightsLibrary::ShowSession(Data, Session); Shown.IsError())
            {
                LUILibrary::Notify(EUINotify::Error, Shown.GetError().Message);
            }
        }
    }

    LUILibrary::Space(8.0f);
    LUILibrary::SectionLabel("Trace channels");
    for (const FInsightsChannel& Channel : LInsightsLibrary::GetChannels())
    {
        bool bOn = Channel.bOn;
        if (LUILibrary::Checkbox(Channel.Name, bOn) && Channel.Channel.IsSet())
        {
            LTraceLibrary::SetChannel(Channel.Channel.GetValue(), bOn);
        }
        if (!Channel.Channel.IsSet())
        {
            LUILibrary::Tooltip("Frames are always recorded.");
        }
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::MeasureText(Channel.Cost, EUIFont::MonoSmall) + LUILibrary::Scaled(4.0f));
        LUILibrary::TextInFont(Channel.Cost, EUIFont::MonoSmall, EUITone::Faint);
    }
    LUILibrary::Space(4.0f);
    {
        const MUIFontScope Small(EUIFont::Small);
        LUILibrary::TextWrapped("Channels choose what this program records, and what programs this panel listens to send. An off channel costs one check; Shipping builds compile tracing out.", EUITone::Faint);
    }
    LUILibrary::EndRegion();
}

void WInsightsWidget::DrawDetails(FInsightsData& Data, float Width, float Height)
{
    LUILibrary::BeginRegion("Details", FVector2(Width, Height), true);
    const FInsightsDetails Details = LInsightsStatsLibrary::GetDetails(Data);
    if (Data.SelectedZone != IndexNone)
    {
        if (LUILibrary::Button("\xE2\x80\xB9 Frame", EUIButton::Ghost))
        {
            LInsightsLibrary::SelectZone(Data, IndexNone);
        }
        LUILibrary::Tooltip("Back to Frame\nClears the picked zone and shows the whole frame again.");
        LUILibrary::SameLine();
    }
    LUILibrary::Heading(Details.Title);

    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Fact", 110.0f), FUIColumn::Stretched("Value")};
    if (!Details.Facts.IsEmpty() && LUILibrary::BeginTable("Facts", Columns, LUILibrary::GetTableHeight(Details.Facts.Num(), false), false))
    {
        for (const FInsightsFact& Fact : Details.Facts)
        {
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            LUILibrary::Text(Fact.Label, EUITone::Muted);
            LUILibrary::TableColumn();
            LUILibrary::TextClipped(Fact.Value, LUILibrary::GetAvailableSize().X, Fact.bWarning ? EUITone::Error : EUITone::Normal);
            if (Fact.Value.Len() > 24)
            {
                LUILibrary::Tooltip(Fact.Value);
            }
        }
        LUILibrary::EndTable();
    }
    if (!Details.Budget.IsEmpty())
    {
        DrawBudget(Details);
    }
    if (!Details.Children.IsEmpty())
    {
        DrawChildren(Data, Details.Children);
    }
    if (!Details.Hint.IsEmpty())
    {
        LUILibrary::Space(6.0f);
        LUILibrary::Message(EUITone::Accent, Details.Hint);
    }
    LUILibrary::EndRegion();
}

void WInsightsWidget::DrawChildren(FInsightsData& Data, TArrayView<const int32> Children)
{
    LUILibrary::Space(6.0f);
    LUILibrary::SectionLabel("Children");
    const FTraceFrame* const Frame = LInsightsLibrary::GetSelectedFrame(Data);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Time", 70.0f)};
    if (Frame != nullptr && LUILibrary::BeginTable("Children", Columns, LUILibrary::GetTableHeight(Children.Num(), false), false))
    {
        for (const int32 Child : Children)
        {
            const FTraceZone& Zone = Frame->Zones[Child];
            const FString Time = LInsightsStatsLibrary::FormatMilliseconds(Zone.GetMilliseconds());
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            if (LUILibrary::SelectableRow(FString::Format("Child.{}", Child), false))
            {
                LInsightsLibrary::SelectZone(Data, Child);
            }
            LUILibrary::Tooltip(FString::Format("{}\nPicks this zone to show its details.", Zone.Name));
            LUILibrary::Swatch(LInsightsStatsLibrary::GetZoneColor(LUILibrary::GetStyle(), Zone.Name));
            LUILibrary::SameLine(6.0f);
            LUILibrary::Text(Zone.Name);
            LUILibrary::TableColumn();
            LUILibrary::AlignRight(LUILibrary::MeasureText(Time, EUIFont::Mono));
            LUILibrary::TextMono(Time, EUITone::Muted);
        }
        LUILibrary::EndTable();
    }
}

void WInsightsWidget::DrawBudget(const FInsightsDetails& Details)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    LUILibrary::Space(6.0f);
    LUILibrary::SectionLabel("Frame budget \xC2\xB7 16.7 ms");
    {
        const WUICanvasWidget Bar("Budget", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(14.0f)));
        const FVector2 Size = Bar.GetSize();
        Bar.FillRect(FVector2::Zero(), Size, Colors.Field, LUILibrary::Scaled(2.0f));
        float X = 0.0f;
        for (const FInsightsBudgetPart& Part : Details.Budget)
        {
            const float Width = LMathLibrary::Min(static_cast<float>(Part.Milliseconds / LInsightsStatsLibrary::Budget60Milliseconds) * Size.X, Size.X - X);
            if (Width <= 0.0f)
            {
                break;
            }
            Bar.FillRect(FVector2(X, 0.0f), FVector2(X + LMathLibrary::Max(Width, 1.0f), Size.Y),
                LInsightsStatsLibrary::GetZoneColor(LUILibrary::GetStyle(), Part.Name));
            if (Bar.IsHovered() && Bar.GetMousePosition().X >= X && Bar.GetMousePosition().X < X + Width)
            {
                LUILibrary::Tooltip(FString::Format("{} \xC2\xB7 {}", Part.Name, LInsightsStatsLibrary::FormatMilliseconds(Part.Milliseconds)));
            }
            X += Width;
        }
    }
    for (const FInsightsBudgetPart& Part : Details.Budget)
    {
        LUILibrary::Swatch(LInsightsStatsLibrary::GetZoneColor(LUILibrary::GetStyle(), Part.Name));
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont(FString::Format("{} {}", Part.Name, LInsightsStatsLibrary::FormatMilliseconds(Part.Milliseconds)), EUIFont::Small, EUITone::Muted);
    }
}
