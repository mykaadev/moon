#include "Insights/UI/SInsights.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Data/FApplicationPanels.h"
    #include "Application/MApplication.h"
    #include "Insights/Library/FInsights.h"
    #include "Insights/Library/FInsightsStats.h"
    #include "Insights/UI/SInsightsFrames.h"
    #include "UI/MUIContext.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"

static constexpr FLogCategory LogInsights = FLogCategory("Insights");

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
    FUIPanelDesc Insights(FApplicationPanels::Insights, "Insights");
    Insights.Group = FUIPanelGroups::Debug;
    Insights.MenuOrder = 20;
    Insights.Icon = EUIIcon::History;
    Insights.DefaultDock = EUIDock::Bottom;
    Insights.bOpenByDefault = false;
    Insights.Draw = [this]()
    {
        DrawPanel();
    };
    Application.GetUI().GetPanels().Register(MoveTemp(Insights));
    RegisterCommands();
    if (const TResult<void> Started = FInsights::Start(Data, Application); Started.IsError())
    {
        FLog::Error(LogInsights, "{}", Started.GetError().Message);
    }
    if (Application.GetCommandLine().GetValue("Trace").IsSet())
    {
        Application.GetUI().FocusPanel(FApplicationPanels::Insights);
    }
}

void SInsights::Stop()
{
    if (!Data.bStarted)
    {
        return;
    }
    Application.GetUI().GetPanels().Unregister(FApplicationPanels::Insights);
    for (const FStringView Name : CommandNames)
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
    FConsoleCommandDesc SaveCommand;
    SaveCommand.Name = FString(CommandNames[0]);
    SaveCommand.Description = "Save the frames Insights shows as an .mtrace file in the traces folder";
    SaveCommand.Run = [this](MConsole& Out, TArrayView<const FString>)
    {
        Out.PrintResult(FInsights::SaveTrace(Data), "Saved");
    };
    Target.RegisterCommand(MoveTemp(SaveCommand));

    FConsoleCommandDesc OpenCommand;
    OpenCommand.Name = FString(CommandNames[1]);
    OpenCommand.Arguments = "<file>";
    OpenCommand.Description = "Show a saved trace in Insights: a path, or a name in the traces folder";
    OpenCommand.Run = [this](MConsole& Out, TArrayView<const FString> Arguments)
    {
        if (Arguments.IsEmpty())
        {
            Out.Print("trace.open needs a file, such as Frames-1-600.mtrace", EConsoleTone::Error);
            return;
        }
        Out.PrintResult(FInsights::OpenTrace(Data, Arguments[0]), FString::Format("Showing {}", Arguments[0]));
        Application.GetUI().FocusPanel(FApplicationPanels::Insights);
    };
    Target.RegisterCommand(MoveTemp(OpenCommand));

    FConsoleCommandDesc ExportCommand;
    ExportCommand.Name = FString(CommandNames[2]);
    ExportCommand.Description = "Write the frames Insights shows as a Chrome trace JSON file, for chrome://tracing and Perfetto";
    ExportCommand.Run = [this](MConsole& Out, TArrayView<const FString>)
    {
        Out.PrintResult(FInsights::ExportTrace(Data), "Exported");
    };
    Target.RegisterCommand(MoveTemp(ExportCommand));

    FConsoleCommandDesc LiveCommand;
    LiveCommand.Name = FString(CommandNames[3]);
    LiveCommand.Description = "Show this program's trace in Insights again";
    LiveCommand.Run = [this](MConsole&, TArrayView<const FString>)
    {
        FInsights::ShowLiveTrace(Data);
    };
    Target.RegisterCommand(MoveTemp(LiveCommand));
}

void SInsights::DrawPanel()
{
    FInsights::MarkPanelDrawn(Data);
    DrawToolbar();

    // Lays out sessions, frames and details; a narrow panel drops sessions, then details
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
    SInsightsFrames::Draw(Data, Room.X - Left - Right - (Left > 0.0f ? Spacing : 0.0f) - (Right > 0.0f ? Spacing : 0.0f), Room.Y);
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
    if (SUI::Button(bStopLabel ? "Stop Recording" : "Record", bStopLabel ? EUIButton::Alert : EUIButton::Outline, bStopLabel ? EUIIcon::Square : EUIIcon::None))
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
    SUI::SameLine(16.0f);
    DrawWindowButtons();
}

void SInsights::DrawWindowButtons()
{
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
        SUI::TextInFont(FString::Format("{} \xE2\x80\x93 {} \xC2\xB7 {:g}\xC3\x97", FInsightsStats::FormatMilliseconds(Window.Start), FInsightsStats::FormatMilliseconds(Window.End), Data.Zoom), EUIFont::MonoSmall, EUITone::Muted);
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
    SUI::BeginRegion("Sessions", FVector2(Width, Height), true);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::SectionLabel("Sessions");
    const TArray<FInsightsSession> Sessions = FInsights::GetSessions(Data, Application);
    for (int32 Index = 0; Index < Sessions.Num(); ++Index)
    {
        const FInsightsSession& Session = Sessions[Index];
        const SUICanvas Row(FString::Format("Session.{}", Index), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(36.0f)));
        const FVector2 Size = Row.GetSize();
        const FColor Fill = Session.bShown ? Colors.Accent.WithAlpha(46) : (Row.IsHovered() ? Colors.Hover : (Index % 2 == 0 ? Colors.Panel : Colors.RowAlt));
        Row.FillRect(FVector2::Zero(), Size, Fill);
        const bool bRunning = Session.Type == EInsightsSessionType::ThisProgram || Session.Type == EInsightsSessionType::Live;
        Row.FillCircle(FVector2(SUI::Scaled(10.0f), SUI::Scaled(12.0f)), SUI::Scaled(3.0f), bRunning ? Colors.Ok : Colors.TextFaint);
        Row.TextInBox(FVector2(SUI::Scaled(20.0f), SUI::Scaled(4.0f)),
            FVector2(Size.X - SUI::Scaled(4.0f), SUI::Scaled(20.0f)), Session.Name, Colors.Text);
        {
            const SUIFontScope Small(EUIFont::MonoSmall);
            Row.TextInBox(FVector2(SUI::Scaled(20.0f), SUI::Scaled(19.0f)),
                FVector2(Size.X - SUI::Scaled(4.0f), Size.Y), Session.Detail,
                Session.Type == EInsightsSessionType::Live ? Colors.Ok : Colors.TextFaint);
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

void SInsights::DrawDetails(float Width, float Height)
{
    SUI::BeginRegion("Details", FVector2(Width, Height), true);
    const FInsightsDetails Details = FInsightsStats::GetDetails(Data);
    if (Data.SelectedZone != IndexNone)
    {
        if (SUI::Button("\xE2\x80\xB9 Frame", EUIButton::Ghost))
        {
            FInsights::SelectZone(Data, IndexNone);
        }
        SUI::Tooltip("Back to Frame\nClears the picked zone and shows the whole frame again.");
        SUI::SameLine();
    }
    SUI::Heading(Details.Title);

    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Fact", 110.0f), FUIColumn::Stretched("Value")};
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
        DrawChildren(Details.Children);
    }
    if (!Details.Hint.IsEmpty())
    {
        SUI::Space(6.0f);
        SUI::Message(EUITone::Accent, Details.Hint);
    }
    SUI::EndRegion();
}

void SInsights::DrawChildren(TArrayView<const int32> Children)
{
    SUI::Space(6.0f);
    SUI::SectionLabel("Children");
    const FTraceFrame* const Frame = FInsights::GetSelectedFrame(Data);
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Time", 70.0f)};
    if (Frame != nullptr && SUI::BeginTable("Children", Columns, SUI::GetTableHeight(Children.Num(), false), false))
    {
        for (const int32 Child : Children)
        {
            const FTraceZone& Zone = Frame->Zones[Child];
            const FString Time = FInsightsStats::FormatMilliseconds(Zone.GetMilliseconds());
            SUI::TableRow();
            SUI::TableColumn();
            if (SUI::SelectableRow(FString::Format("Child.{}", Child), false))
            {
                FInsights::SelectZone(Data, Child);
            }
            SUI::Tooltip(FString::Format("{}\nPicks this zone to show its details.", Zone.Name));
            SUI::Swatch(FInsightsStats::GetZoneColor(SUI::GetStyle(), Zone.Name));
            SUI::SameLine(6.0f);
            SUI::Text(Zone.Name);
            SUI::TableColumn();
            SUI::AlignRight(SUI::MeasureText(Time, EUIFont::Mono));
            SUI::TextMono(Time, EUITone::Muted);
        }
        SUI::EndTable();
    }
}

void SInsights::DrawBudget(const FInsightsDetails& Details)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::Space(6.0f);
    SUI::SectionLabel("Frame budget \xC2\xB7 16.7 ms");
    {
        const SUICanvas Bar("Budget", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(14.0f)));
        const FVector2 Size = Bar.GetSize();
        Bar.FillRect(FVector2::Zero(), Size, Colors.Field, SUI::Scaled(2.0f));
        float X = 0.0f;
        for (const FInsightsBudgetPart& Part : Details.Budget)
        {
            const float Width = FMath::Min(static_cast<float>(Part.Milliseconds / FInsightsStats::Budget60Milliseconds) * Size.X, Size.X - X);
            if (Width <= 0.0f)
            {
                break;
            }
            Bar.FillRect(FVector2(X, 0.0f), FVector2(X + FMath::Max(Width, 1.0f), Size.Y),
                FInsightsStats::GetZoneColor(SUI::GetStyle(), Part.Name));
            if (Bar.IsHovered() && Bar.GetMousePosition().X >= X && Bar.GetMousePosition().X < X + Width)
            {
                SUI::Tooltip(FString::Format("{} \xC2\xB7 {}", Part.Name, FInsightsStats::FormatMilliseconds(Part.Milliseconds)));
            }
            X += Width;
        }
    }
    for (const FInsightsBudgetPart& Part : Details.Budget)
    {
        SUI::Swatch(FInsightsStats::GetZoneColor(SUI::GetStyle(), Part.Name));
        SUI::SameLine(6.0f);
        SUI::TextInFont(FString::Format("{} {}", Part.Name, FInsightsStats::FormatMilliseconds(Part.Milliseconds)), EUIFont::Small, EUITone::Muted);
    }
}

#endif
