#include "Editor/TestsPanel/Tools/MTestsTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"
#include "Editor/TestsPanel/Libraries/LTestsLibrary.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

// The share of the panel that the list has, and its least width in UI pixels
static constexpr float ListShare = 0.42f;
static constexpr float LeastList = 260.0f;

// The width of the search field, in UI pixels
static constexpr float SearchWidth = 160.0f;

MTestsTool::MTestsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    LTestsLibrary::RegisterCommands(*this, Data, Editor);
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

MTestsTool::~MTestsTool()
{
    LTestsLibrary::Stop(Data);
    LEditorTasksLibrary::Remove(Editor, Data.TaskId);
}

void MTestsTool::Draw()
{
    if (!Data.bListed && !LTestsLibrary::IsBusy(Data))
    {
        if (const TResult<void> Listed = LTestsLibrary::List(Data, Editor, Data.bEngine); Listed.IsError())
        {
            LUILibrary::Notify(EUINotify::Error, Listed.GetError().Message);
        }
    }
    DrawBar();
    LUILibrary::Space(4.0f);
    for (const FString& Error : Data.Errors)
    {
        LUILibrary::TextWrapped(Error, EUITone::Error);
    }
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float List = LMathLibrary::Max(Room.X * ListShare, LUILibrary::Scaled(LeastList));
    DrawTests(FVector2(List, Room.Y));
    LUILibrary::SameLine();
    DrawDetails(FVector2(Room.X - List - LUILibrary::GetItemSpacing().X, Room.Y));
}

void MTestsTool::DrawBar()
{
    const bool bBusy = LTestsLibrary::IsBusy(Data);
    const int32 Picked = LTestsLibrary::CountPicked(Data);
    const int32 Failed = LTestsLibrary::Count(Data, ETestState::Failed);
    if (bBusy)
    {
        if (LUILibrary::Button("Stop", EUIButton::Outline, EUIIcon::Square))
        {
            LTestsLibrary::Stop(Data);
        }
        LUILibrary::Tooltip("Stop\nStops the tests that are running.");
    }
    else
    {
        if (LUILibrary::Button("Run All", EUIButton::Primary, EUIIcon::Play))
        {
            Run(ETestPick::All);
        }
        LUILibrary::Tooltip("Run All\nRuns every test in the list.");
    }
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(bBusy || Picked == 0);
        if (LUILibrary::Button(Picked == 0 ? FString("Run Picked##Picked") : FString::Format("Run Picked ({})##Picked", Picked)))
        {
            Run(ETestPick::Picked);
        }
        LUILibrary::Tooltip("Run Picked\nRuns only the tests you ticked.");
    }
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(bBusy || Failed == 0);
        if (LUILibrary::Button(Failed == 0 ? FString("Run Failed##Failed") : FString::Format("Run Failed ({})##Failed", Failed)))
        {
            Run(ETestPick::Failed);
        }
        LUILibrary::Tooltip("Run Failed\nRuns again only the tests that failed.");
    }
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(bBusy);
        static constexpr FStringView Whose[] = {"Game", "Engine"};
        static constexpr FStringView Tooltips[] = {"Game\nLists the tests of this project.", "Engine\nLists the tests of the engine itself."};
        int32 Chosen = Data.bEngine ? 1 : 0;
        if (LUILibrary::Segmented("Whose", Whose, Chosen, Tooltips))
        {
            Data.bEngine = Chosen == 1;
            Data.bListed = false;
        }
    }
    LUILibrary::SameLine();
    LUILibrary::SetNextWidth(LUILibrary::Scaled(SearchWidth));
    (void)LUILibrary::SearchBox("Search", Data.Search, "Search tests");
    LUILibrary::SameLine(10.0f);
    LUILibrary::AlignToFields();
    LUILibrary::Text(LTestsLibrary::Describe(Data), Failed > 0 ? EUITone::Error : EUITone::Muted);
}

void MTestsTool::DrawTests(FVector2 Size)
{
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Test"), FUIColumn::Fixed("Time", 60.0f)};
    LUILibrary::BeginRegion("TestList", Size);
    if (LUILibrary::BeginTable("Tests", Columns, 0.0f, true))
    {
        // The groups stand in the order of their first test
        TArray<FString> Groups;
        for (const FTestEntry& Test : Data.Tests)
        {
            if (LTestsLibrary::IsShown(Data, Test))
            {
                Groups.AddUnique(Test.Group);
            }
        }
        for (const FString& Group : Groups)
        {
            DrawGroup(Group);
            for (FTestEntry& Test : Data.Tests)
            {
                if (Test.Group == Group && LTestsLibrary::IsShown(Data, Test))
                {
                    DrawTest(Test);
                }
            }
        }
        LUILibrary::EndTable();
    }
    LUILibrary::EndRegion();
}

void MTestsTool::DrawGroup(FStringView Group)
{
    int32 All = 0;
    int32 Picked = 0;
    int32 Failed = 0;
    for (const FTestEntry& Test : Data.Tests)
    {
        if (Test.Group == Group && LTestsLibrary::IsShown(Data, Test))
        {
            ++All;
            Picked += Test.bPicked ? 1 : 0;
            Failed += Test.State == ETestState::Failed ? 1 : 0;
        }
    }
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    bool bPicked = Picked == All;
    if (LUILibrary::Checkbox(FString::Format("##Group.{}", Group), bPicked))
    {
        LTestsLibrary::Pick(Data, Group, bPicked);
    }
    LUILibrary::Tooltip(FString::Format("{}\nTicks or unticks every test in this group.", Group));
    LUILibrary::SameLine(6.0f);
    LUILibrary::TextInFont(Group, EUIFont::Strong);
    LUILibrary::SameLine(6.0f);
    LUILibrary::Text(Failed == 0 ? FString::Format("{}", All) : FString::Format("{} \xC2\xB7 {} failed", All, Failed), Failed == 0 ? EUITone::Faint : EUITone::Error);
    LUILibrary::TableColumn();
}

void MTestsTool::DrawTest(FTestEntry& Test)
{
    const MUIIdScope Scope(Test.Name);
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow("Row", Test.Name == Data.Selected))
    {
        Data.Selected = Test.Name;
    }
    LUILibrary::Tooltip(FString::Format("{}\nShows what this test does and how it went.", Test.Title));
    LUILibrary::Space(14.0f);
    LUILibrary::SameLine();
    (void)LUILibrary::Checkbox("##Picked", Test.bPicked);
    LUILibrary::Tooltip("Pick\nTicks this test for Run Picked.");
    LUILibrary::SameLine(6.0f);
    const bool bGood = Test.State == ETestState::Good;
    const bool bFailed = Test.State == ETestState::Failed;
    const FUIIcon Icon = bFailed ? EUIIcon::CircleX : (bGood ? EUIIcon::CircleCheck : (Test.State == ETestState::Waiting ? EUIIcon::RefreshCw : EUIIcon::Ellipsis));
    LUILibrary::Icon(Icon, bFailed ? EUITone::Error : (bGood ? EUITone::Ok : (Test.State == ETestState::Waiting ? EUITone::Accent : EUITone::Dim)));
    LUILibrary::SameLine(6.0f);
    LUILibrary::Text(Test.Title, Test.State == ETestState::NotRun ? EUITone::Muted : EUITone::Normal);
    LUILibrary::TableColumn();
    if (bGood || bFailed)
    {
        LUILibrary::Text(FString::Format("{:.1f} s", Test.Seconds), EUITone::Faint);
    }
}

void MTestsTool::DrawDetails(FVector2 Size)
{
    LUILibrary::BeginPanel("TestDetails", Size, EUISurface::Panel);
    const FTestEntry* const Test = LTestsLibrary::GetSelected(Data);
    if (Test == nullptr)
    {
        LUILibrary::TextWrapped("Select a test to see how it went.", EUITone::Faint);
        LUILibrary::EndPanel();
        return;
    }
    LUILibrary::Heading(Test->Title);
    static constexpr FStringView States[] = {"Not run yet", "Waiting", "Good", "Failed"};
    static constexpr EUITone Tones[] = {EUITone::Faint, EUITone::Accent, EUITone::Ok, EUITone::Error};
    LUILibrary::AlignToFields();
    LUILibrary::Text(States[static_cast<int32>(Test->State)], Tones[static_cast<int32>(Test->State)]);
    if (Test->State == ETestState::Failed)
    {
        if (const FString Source = LTestsLibrary::FindSource(*Test, Editor); !Source.IsEmpty())
        {
            LUILibrary::SameLine(10.0f);
            if (LUILibrary::Button("Open Code", EUIButton::Outline, EUIIcon::Code))
            {
                if (const TResult<void> Opened = LPlatformShellLibrary::OpenFile(Source); Opened.IsError())
                {
                    LUILibrary::Notify(EUINotify::Error, Opened.GetError().Message);
                }
            }
            LUILibrary::Tooltip(Source);
        }
        DrawPictures(LTestsLibrary::FindPictures(Data, *Test, Editor));
        LUILibrary::Space(4.0f);
        DrawOutput(*Test);
    }
    LUILibrary::EndPanel();
}

void MTestsTool::DrawOutput(const FTestEntry& Test)
{
    // What went wrong stands first, and then what came before it
    const int32 Start = LTestsLibrary::FindWrongLine(Test);
    for (int32 Offset = 0; Offset < Test.Output.Num(); ++Offset)
    {
        const int32 Index = (Start + Offset) % Test.Output.Num();
        if (Index == 0 && Start > 0)
        {
            LUILibrary::Space(6.0f);
            LUILibrary::TextInFont("Before that", EUIFont::Small, EUITone::Faint);
        }
        const FString& Line = Test.Output[Index];
        LUILibrary::TextInFont(Line, EUIFont::MonoSmall, LTestsLibrary::IsWrong(Line) ? EUITone::Error : EUITone::Muted);
    }
}

void MTestsTool::DrawPictures(const FTestPictures& Pictures)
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
    LUILibrary::Space(4.0f);
    const float Gap = LUILibrary::GetItemSpacing().X;
    const float Width = (LUILibrary::GetAvailableSize().X - Gap * static_cast<float>(Shown - 1)) / static_cast<float>(Shown);
    bool bFirst = true;
    for (int32 Index = 0; Index < GetArrayCount(Ids); ++Index)
    {
        if (Ids[Index] == 0)
        {
            continue;
        }
        if (!bFirst)
        {
            LUILibrary::SameLine();
        }
        bFirst = false;
        LUILibrary::BeginGroup();
        LUILibrary::TextInFont(Names[Index], EUIFont::Small, EUITone::Faint);
        LUILibrary::Image(Ids[Index], FVector2(Width, Width * Pictures.Size.Y / Pictures.Size.X));
        LUILibrary::EndGroup();
    }
}

void MTestsTool::Run(ETestPick Pick)
{
    if (const TResult<void> Started = LTestsLibrary::Run(Data, Editor, Pick); Started.IsError())
    {
        LUILibrary::Notify(EUINotify::Warning, Started.GetError().Message);
    }
}
