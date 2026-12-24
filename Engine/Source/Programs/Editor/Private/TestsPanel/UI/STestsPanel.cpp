#include "TestsPanel/UI/STestsPanel.h"

#include "MEditor.h"
#include "Platform/Library/FPlatformShell.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Rendering/MTexture.h"
#include "Tasks/Library/FEditorTasks.h"
#include "TestsPanel/Library/FTests.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

// The share of the panel that the list has, and its least width in UI pixels
static constexpr float ListShare = 0.42f;
static constexpr float LeastList = 260.0f;

// The width of the search field, in UI pixels
static constexpr float SearchWidth = 160.0f;

STestsPanel::STestsPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FTests::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel(FEditorPanels::Tests, "Tests");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::CircleCheck;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(900.0f, 420.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

STestsPanel::~STestsPanel()
{
    FTests::Stop(Data);
    FEditorTasks::Remove(Editor, Data.TaskId);
}

void STestsPanel::Draw()
{
    if (!Data.bListed && !FTests::IsBusy(Data))
    {
        if (const TResult<void> Listed = FTests::List(Data, Editor, Data.bEngine); Listed.IsError())
        {
            SUI::Notify(EUINotify::Error, Listed.GetError().Message);
        }
    }
    DrawBar();
    SUI::Space(4.0f);
    for (const FString& Error : Data.Errors)
    {
        SUI::TextWrapped(Error, EUITone::Error);
    }
    const FVector2 Room = SUI::GetAvailableSize();
    const float List = FMath::Max(Room.X * ListShare, SUI::Scaled(LeastList));
    DrawTests(FVector2(List, Room.Y));
    SUI::SameLine();
    DrawDetails(FVector2(Room.X - List - SUI::GetItemSpacing().X, Room.Y));
}

void STestsPanel::DrawBar()
{
    const bool bBusy = FTests::IsBusy(Data);
    const int32 Picked = FTests::CountPicked(Data);
    const int32 Failed = FTests::Count(Data, ETestState::Failed);
    if (bBusy)
    {
        if (SUI::Button("Stop", EUIButton::Outline, EUIIcon::Square))
        {
            FTests::Stop(Data);
        }
        SUI::Tooltip("Stop\nStops the tests that are running.");
    }
    else
    {
        if (SUI::Button("Run All", EUIButton::Primary, EUIIcon::Play))
        {
            Run(ETestPick::All);
        }
        SUI::Tooltip("Run All\nRuns every test in the list.");
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(bBusy || Picked == 0);
        if (SUI::Button(Picked == 0 ? FString("Run Picked##Picked") : FString::Format("Run Picked ({})##Picked", Picked)))
        {
            Run(ETestPick::Picked);
        }
        SUI::Tooltip("Run Picked\nRuns only the tests you ticked.");
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(bBusy || Failed == 0);
        if (SUI::Button(Failed == 0 ? FString("Run Failed##Failed") : FString::Format("Run Failed ({})##Failed", Failed)))
        {
            Run(ETestPick::Failed);
        }
        SUI::Tooltip("Run Failed\nRuns again only the tests that failed.");
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(bBusy);
        static constexpr FStringView Whose[] = {"Game", "Engine"};
        static constexpr FStringView Tooltips[] = {"Game\nLists the tests of this project.", "Engine\nLists the tests of the engine itself."};
        int32 Chosen = Data.bEngine ? 1 : 0;
        if (SUI::Segmented("Whose", Whose, Chosen, Tooltips))
        {
            Data.bEngine = Chosen == 1;
            Data.bListed = false;
        }
    }
    SUI::SameLine();
    SUI::SetNextWidth(SUI::Scaled(SearchWidth));
    (void)SUI::SearchBox("Search", Data.Search, "Search tests");
    SUI::SameLine(10.0f);
    SUI::AlignToFields();
    SUI::Text(FTests::Describe(Data), Failed > 0 ? EUITone::Error : EUITone::Muted);
}

void STestsPanel::DrawTests(FVector2 Size)
{
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Test"), FUIColumn::Fixed("Time", 60.0f)};
    SUI::BeginRegion("TestList", Size);
    if (SUI::BeginTable("Tests", Columns, 0.0f, true))
    {
        // The groups stand in the order of their first test
        TArray<FString> Groups;
        for (const FTestEntry& Test : Data.Tests)
        {
            if (FTests::IsShown(Data, Test))
            {
                Groups.AddUnique(Test.Group);
            }
        }
        for (const FString& Group : Groups)
        {
            DrawGroup(Group);
            for (FTestEntry& Test : Data.Tests)
            {
                if (Test.Group == Group && FTests::IsShown(Data, Test))
                {
                    DrawTest(Test);
                }
            }
        }
        SUI::EndTable();
    }
    SUI::EndRegion();
}

void STestsPanel::DrawGroup(FStringView Group)
{
    int32 All = 0;
    int32 Picked = 0;
    int32 Failed = 0;
    for (const FTestEntry& Test : Data.Tests)
    {
        if (Test.Group == Group && FTests::IsShown(Data, Test))
        {
            ++All;
            Picked += Test.bPicked ? 1 : 0;
            Failed += Test.State == ETestState::Failed ? 1 : 0;
        }
    }
    SUI::TableRow();
    SUI::TableColumn();
    bool bPicked = Picked == All;
    if (SUI::Checkbox(FString::Format("##Group.{}", Group), bPicked))
    {
        FTests::Pick(Data, Group, bPicked);
    }
    SUI::Tooltip(FString::Format("{}\nTicks or unticks every test in this group.", Group));
    SUI::SameLine(6.0f);
    SUI::TextInFont(Group, EUIFont::Strong);
    SUI::SameLine(6.0f);
    SUI::Text(Failed == 0 ? FString::Format("{}", All) : FString::Format("{} \xC2\xB7 {} failed", All, Failed), Failed == 0 ? EUITone::Faint : EUITone::Error);
    SUI::TableColumn();
}

void STestsPanel::DrawTest(FTestEntry& Test)
{
    const SUIIdScope Scope(Test.Name);
    SUI::TableRow();
    SUI::TableColumn();
    if (SUI::SelectableRow("Row", Test.Name == Data.Selected))
    {
        Data.Selected = Test.Name;
    }
    SUI::Tooltip(FString::Format("{}\nShows what this test does and how it went.", Test.Title));
    SUI::Space(14.0f);
    SUI::SameLine();
    (void)SUI::Checkbox("##Picked", Test.bPicked);
    SUI::Tooltip("Pick\nTicks this test for Run Picked.");
    SUI::SameLine(6.0f);
    const bool bGood = Test.State == ETestState::Good;
    const bool bFailed = Test.State == ETestState::Failed;
    const FUIIcon Icon = bFailed ? EUIIcon::CircleX : (bGood ? EUIIcon::CircleCheck : (Test.State == ETestState::Waiting ? EUIIcon::RefreshCw : EUIIcon::Ellipsis));
    SUI::Icon(Icon, bFailed ? EUITone::Error : (bGood ? EUITone::Ok : (Test.State == ETestState::Waiting ? EUITone::Accent : EUITone::Dim)));
    SUI::SameLine(6.0f);
    SUI::Text(Test.Title, Test.State == ETestState::NotRun ? EUITone::Muted : EUITone::Normal);
    SUI::TableColumn();
    if (bGood || bFailed)
    {
        SUI::Text(FString::Format("{:.1f} s", Test.Seconds), EUITone::Faint);
    }
}

void STestsPanel::DrawDetails(FVector2 Size)
{
    SUI::BeginPanel("TestDetails", Size, EUISurface::Panel);
    const FTestEntry* const Test = FTests::GetSelected(Data);
    if (Test == nullptr)
    {
        SUI::TextWrapped("Select a test to see how it went.", EUITone::Faint);
        SUI::EndPanel();
        return;
    }
    SUI::Heading(Test->Title);
    static constexpr FStringView States[] = {"Not run yet", "Waiting", "Good", "Failed"};
    static constexpr EUITone Tones[] = {EUITone::Faint, EUITone::Accent, EUITone::Ok, EUITone::Error};
    SUI::AlignToFields();
    SUI::Text(States[static_cast<int32>(Test->State)], Tones[static_cast<int32>(Test->State)]);
    if (Test->State == ETestState::Failed)
    {
        if (const FString Source = FTests::FindSource(*Test, Editor); !Source.IsEmpty())
        {
            SUI::SameLine(10.0f);
            if (SUI::Button("Open Code", EUIButton::Outline, EUIIcon::Code))
            {
                if (const TResult<void> Opened = FPlatformShell::OpenFile(Source); Opened.IsError())
                {
                    SUI::Notify(EUINotify::Error, Opened.GetError().Message);
                }
            }
            SUI::Tooltip(Source);
        }
        DrawPictures(FTests::FindPictures(Data, *Test, Editor));
        SUI::Space(4.0f);
        DrawOutput(*Test);
    }
    SUI::EndPanel();
}

void STestsPanel::DrawOutput(const FTestEntry& Test)
{
    // What went wrong stands first, and then what came before it
    const int32 Start = FTests::FindWrongLine(Test);
    for (int32 Offset = 0; Offset < Test.Output.Num(); ++Offset)
    {
        const int32 Index = (Start + Offset) % Test.Output.Num();
        if (Index == 0 && Start > 0)
        {
            SUI::Space(6.0f);
            SUI::TextInFont("Before that", EUIFont::Small, EUITone::Faint);
        }
        const FString& Line = Test.Output[Index];
        SUI::TextInFont(Line, EUIFont::MonoSmall, FTests::IsWrong(Line) ? EUITone::Error : EUITone::Muted);
    }
}

void STestsPanel::DrawPictures(const FTestPictures& Pictures)
{
    const uint64 Ids[] = {Pictures.Expected, Pictures.Drawn, Pictures.Difference};
    static constexpr FStringView Names[] = {"Expected", "Drawn", "Difference"};
    int32 Shown = 0;
    for (const uint64 Id : Ids)
    {
        Shown += Id != 0 ? 1 : 0;
    }
    if (Shown == 0 || Pictures.Size.X <= 0.0f)
    {
        return;
    }
    SUI::Space(4.0f);
    const float Gap = SUI::GetItemSpacing().X;
    const float Width = (SUI::GetAvailableSize().X - Gap * static_cast<float>(Shown - 1)) / static_cast<float>(Shown);
    bool bFirst = true;
    for (int32 Index = 0; Index < GetArrayCount(Ids); ++Index)
    {
        if (Ids[Index] == 0)
        {
            continue;
        }
        if (!bFirst)
        {
            SUI::SameLine();
        }
        bFirst = false;
        SUI::BeginGroup();
        SUI::TextInFont(Names[Index], EUIFont::Small, EUITone::Faint);
        SUI::Image(Ids[Index], FVector2(Width, Width * Pictures.Size.Y / Pictures.Size.X));
        SUI::EndGroup();
    }
}

void STestsPanel::Run(ETestPick Pick)
{
    if (const TResult<void> Started = FTests::Run(Data, Editor, Pick); Started.IsError())
    {
        SUI::Notify(EUINotify::Warning, Started.GetError().Message);
    }
}
