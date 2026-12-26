#include "Editor/TestsPanel/Libraries/LTestsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Objects/MRenderer.h"
#include "UI/Objects/MUIContext.h"

void LTestsLibrary::RegisterCommands(MEditorTool& Tool, FTestsData& Data, MEditor& Editor)
{
    FCommandDesc RunCommand("test.run", "Run Tests");
    RunCommand.Category = "Test";
    RunCommand.Description = "Builds the tests of the open list and runs them all, or the failed ones.";
    RunCommand.Inputs = {FCommandInput::MakeOptional("failed", "bool", "Only the tests that failed the last time")};
    RunCommand.CanRun = [&Data]() { return !IsBusy(Data); };
    RunCommand.Run = [&Data, &Editor](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Tests);
        ENGINE_RETURN_IF_ERROR(Run(Data, Editor, Arguments.IsOn("failed") ? ETestPick::Failed : ETestPick::All));
        return FCommandResult("Running the tests.");
    };
    Tool.RegisterCommand(MoveTemp(RunCommand));

    FCommandDesc StopCommand("test.stop", "Stop Tests");
    StopCommand.Category = "Test";
    StopCommand.Description = "Stops the tests that run.";
    StopCommand.CanRun = [&Data]() { return IsBusy(Data); };
    StopCommand.Run = [&Data](const FCommandArguments&) -> TResult<FCommandResult>
    {
        Stop(Data);
        return FCommandResult("Stopped the tests.");
    };
    Tool.RegisterCommand(MoveTemp(StopCommand));
}

TResult<void> LTestsLibrary::List(FTestsData& Data, MEditor& Editor, bool bEngine)
{
    if (IsBusy(Data))
    {
        return MakeError("The tests are busy. Wait, or stop them.");
    }
    Data.Tests.Clear();
    Data.Selected.Clear();
    Data.bEngine = bEngine;
    Data.bListed = true;
    return Start(Data, Editor, {FString("--list")}, "Looking for tests");
}

TResult<void> LTestsLibrary::Run(FTestsData& Data, MEditor& Editor, ETestPick Pick)
{
    if (IsBusy(Data))
    {
        return MakeError("The tests run already.");
    }
    TArray<FString> Names;
    for (FTestEntry& Test : Data.Tests)
    {
        if (Pick == ETestPick::All || (Pick == ETestPick::Picked ? Test.bPicked : Test.State == ETestState::Failed))
        {
            Names.Add(Test.Name);
        }
    }
    if (Names.IsEmpty() && !Data.Tests.IsEmpty())
    {
        return MakeError("No test is chosen.");
    }
    for (FTestEntry& Test : Data.Tests)
    {
        if (Names.Contains(Test.Name))
        {
            Test.State = ETestState::Waiting;
            Test.Output.Clear();
        }
    }

    // All of them need no names, and a list that is not there yet comes from the run itself
    Data.Pictures.Clear();
    TArray<FString> Arguments = {FString("--test")};
    if (Pick != ETestPick::All)
    {
        Arguments.Append({FString("--only"), FString::Join(Names, ",")});
    }
    return Start(Data, Editor, MoveTemp(Arguments), "Running tests");
}

TResult<void> LTestsLibrary::Start(FTestsData& Data, MEditor& Editor, TArray<FString> Arguments, FStringView Name)
{
    Arguments.Insert(FString(LBuildLibrary::GetConfigurationName()), 0);
    if (!Data.bEngine)
    {
        Arguments.Append({FString("--project"), LPathLibrary::GetDirectory(Editor.GetProjectFile())});
    }
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::CreateTool(ENGINE_DIRECTORY, Arguments, Name);
    if (Started.IsError())
    {
        Stop(Data);
        return Started.GetError();
    }
    Data.Task = Started.StealValue();
    Data.Reading = IndexNone;
    Data.Errors.Clear();

    // It goes on as a background task, so also with the panel closed
    LEditorTasksLibrary::Remove(Editor, Data.TaskId);
    FEditorTask Task;
    Task.Text = FString(Name);
    Task.Update = [&Data](FEditorTask& Shown)
    {
        const bool bBusy = Update(Data);
        const FBuildSteps Steps = Data.Task->GetSteps();
        Shown.Done = Steps.Done;
        Shown.Total = Steps.Total;
        return bBusy;
    };
    Task.Cancel = [&Data]() { Stop(Data); };
    Data.TaskId = LEditorTasksLibrary::Start(Editor, MoveTemp(Task));
    return {};
}

void LTestsLibrary::Stop(FTestsData& Data)
{
    if (IsBusy(Data))
    {
        Data.Task->Cancel();
    }
    for (FTestEntry& Test : Data.Tests)
    {
        Test.State = Test.State == ETestState::Waiting ? ETestState::NotRun : Test.State;
    }
}

bool LTestsLibrary::Update(FTestsData& Data)
{
    if (!IsBusy(Data))
    {
        return false;
    }
    Data.Task->Update();
    for (const FString& Line : Data.Task->TakeNewLines())
    {
        ReadLine(Data, Line);
    }
    if (IsBusy(Data))
    {
        return true;
    }

    // A build that failed leaves tests that never ran; a failed one is shown first
    Stop(Data);
    const FTestEntry* const Failed = Data.Tests.FindByPredicate([](const FTestEntry& Test) { return Test.State == ETestState::Failed; });
    if (const FTestEntry* const Selected = GetSelected(Data); Failed != nullptr && (Selected == nullptr || Selected->State != ETestState::Failed))
    {
        Data.Selected = Failed->Name;
    }
    return false;
}

void LTestsLibrary::ReadLine(FTestsData& Data, FStringView Line)
{
    const FString Text = FString(Line).Replace("\r", "");
    if (Text.StartsWith(NamePrefix))
    {
        Data.Tests.Add(Make(Text.Mid(NamePrefix.Len())));
        return;
    }

    // "[2/7] good   Name (1.2 s)", and after a failed one its output
    const int32 Close = Text.StartsWith("[") ? Text.Find("] ") : IndexNone;
    const FString Rest = Close == IndexNone ? FString() : Text.Mid(Close + 2);
    const bool bFailed = Rest.StartsWith("FAILED ");
    if (bFailed || Rest.StartsWith("good "))
    {
        const FString Ended = Rest.Mid(7).TrimStartAndEnd();
        const int32 Open = Ended.FindLast(" (");
        const FString Name = Open == IndexNone ? Ended : Ended.Left(Open);
        int32 Index = Data.Tests.IndexOfByPredicate([&Name](const FTestEntry& Test) { return Test.Name == Name; });
        if (Index == IndexNone)
        {
            Index = Data.Tests.Num();
            Data.Tests.Add(Make(Name));
        }
        FTestEntry& Test = Data.Tests[Index];
        Test.State = bFailed ? ETestState::Failed : ETestState::Good;
        Test.Seconds = Open == IndexNone ? 0.0f : Ended.Mid(Open + 2).Replace(" s)", "").ToFloat().Get(0.0f);
        Test.Output.Clear();
        Data.Reading = bFailed ? Index : IndexNone;
        return;
    }
    if (Text.EndsWith(" tests are good.") || Text.Contains(" tests failed: "))
    {
        Data.Reading = IndexNone;
        return;
    }
    if (Data.Tests.IsValidIndex(Data.Reading))
    {
        if (TArray<FString>& Output = Data.Tests[Data.Reading].Output; Output.Num() < MaxOutput)
        {
            Output.Add(Text);
        }
        return;
    }
    if (Text.Contains("error:") && Data.Errors.Num() < MaxErrors)
    {
        Data.Errors.Add(Text);
    }
}

FTestEntry LTestsLibrary::Make(FStringView Name)
{
    FTestEntry Test;
    Test.Name = FString(Name);
    const int32 Dot = Name.Find(".");
    const int32 Picture = Name.Find(PicturePart);
    const int32 Script = Name.Find(ScriptPart);
    if (Picture != IndexNone)
    {
        Test.Group = "Pictures";
        Test.Title = FString(Name.Mid(Picture + PicturePart.Len()));
    }
    else if (Script != IndexNone)
    {
        Test.Group = "Editor scripts";
        Test.Title = FString(Name.Mid(Script + ScriptPart.Len()));
    }
    else
    {
        Test.Group = Dot == IndexNone ? "Code" : (Name.StartsWith("Templates.") ? "Templates" : "Programs");
        Test.Title = Test.Name;
    }
    return Test;
}

bool LTestsLibrary::IsBusy(const FTestsData& Data)
{
    return Data.Task.IsValid() && Data.Task->IsBuilding();
}

bool LTestsLibrary::IsShown(const FTestsData& Data, const FTestEntry& Test)
{
    return LTextSearchLibrary::Matches(Data.Search, {Test.Name});
}

int32 LTestsLibrary::Count(const FTestsData& Data, ETestState State)
{
    int32 Found = 0;
    for (const FTestEntry& Test : Data.Tests)
    {
        Found += Test.State == State ? 1 : 0;
    }
    return Found;
}

int32 LTestsLibrary::CountPicked(const FTestsData& Data)
{
    int32 Found = 0;
    for (const FTestEntry& Test : Data.Tests)
    {
        Found += Test.bPicked ? 1 : 0;
    }
    return Found;
}

void LTestsLibrary::Pick(FTestsData& Data, FStringView Group, bool bPicked)
{
    for (FTestEntry& Test : Data.Tests)
    {
        if (Test.Group == Group && IsShown(Data, Test))
        {
            Test.bPicked = bPicked;
        }
    }
}

FString LTestsLibrary::Describe(const FTestsData& Data)
{
    const int32 Waiting = Count(Data, ETestState::Waiting);
    const int32 Good = Count(Data, ETestState::Good);
    const int32 Failed = Count(Data, ETestState::Failed);
    if (IsBusy(Data))
    {
        const FBuildSteps Steps = Data.Task->GetSteps();
        return Waiting == 0 ? FString("Looking for tests") : (Steps.Total == 0 ? FString("Building") : FString::Format("{} of {}", Steps.Done, Steps.Total));
    }
    if (Data.Tests.IsEmpty())
    {
        return FString("No tests");
    }
    if (Good + Failed == 0)
    {
        return FString::FormatCount(Data.Tests.Num(), "test", "tests");
    }
    return Failed == 0 ? FString::Format("{} good", Good) : FString::Format("{} good \xC2\xB7 {} failed", Good, Failed);
}

const FTestEntry* LTestsLibrary::GetSelected(const FTestsData& Data)
{
    return Data.Tests.FindByPredicate([&Data](const FTestEntry& Test) { return Test.Name == Data.Selected; });
}

bool LTestsLibrary::IsWrong(FStringView Line)
{
    return Line.Contains("ERROR") || Line.Contains("error:") || Line.Contains("Error: ") || Line.Contains(" differs");
}

int32 LTestsLibrary::FindWrongLine(const FTestEntry& Test)
{
    // The lines above an error name its test case, up to a line of "="
    int32 Index = Test.Output.IndexOfByPredicate([](const FString& Line) { return IsWrong(Line); });
    const int32 Wrong = Index;
    while (Index > 0 && !Test.Output[Index].StartsWith("====="))
    {
        --Index;
    }
    return Wrong == IndexNone ? 0 : (Test.Output[Index].StartsWith("=====") ? Index + 1 : Wrong);
}

FString LTestsLibrary::FindSource(const FTestEntry& Test, const MEditor& Editor)
{
    // The first file of code from the error on
    for (int32 Index = FindWrongLine(Test); Index < Test.Output.Num(); ++Index)
    {
        const FString& Line = Test.Output[Index];
        const int32 End = Line.Find(".cpp");
        if (End != IndexNone)
        {
            const FString File = Line.Left(End + 4).TrimStartAndEnd();
            if (LFileSystemLibrary::IsFile(File))
            {
                return File;
            }
        }
    }
    const FString Tests = LPathLibrary::Combine(LPathLibrary::GetDirectory(Editor.GetProjectFile()), "Tests");
    const FString File = Test.Group == "Pictures" ? LPathLibrary::Combine(Tests, FString::Format("Golden/{}.toml", Test.Title))
                                                  : LPathLibrary::Combine(Tests, FString::Format("Editor/{}.commands", Test.Title));
    return LFileSystemLibrary::IsFile(File) ? File : FString();
}

FTestPictures LTestsLibrary::FindPictures(FTestsData& Data, const FTestEntry& Test, MEditor& Editor)
{
    FTestPictures Pictures;
    if (Test.Group != "Pictures" || Test.State != ETestState::Failed)
    {
        return Pictures;
    }
    const FString Project = LPathLibrary::GetDirectory(Editor.GetProjectFile());
    const FString Made = LPathLibrary::Combine(Project, FString::Format("Intermediate/Build/{}/Tests/Golden/{}", LBuildLibrary::GetConfigurationName(), Test.Title));
    const ATextureAsset* const Expected = LoadPicture(Data, Editor, LPathLibrary::Combine(Project, FString::Format("Tests/Golden/{}.png", Test.Title)));
    const ATextureAsset* const Drawn = LoadPicture(Data, Editor, FString::Format("{}.actual.png", Made));
    const ATextureAsset* const Difference = LoadPicture(Data, Editor, FString::Format("{}.difference.png", Made));
    Pictures.Expected = Expected != nullptr ? Expected->GetUITextureId() : 0;
    Pictures.Drawn = Drawn != nullptr ? Drawn->GetUITextureId() : 0;
    Pictures.Difference = Difference != nullptr ? Difference->GetUITextureId() : 0;
    Pictures.Size = Drawn != nullptr ? Drawn->GetSize() : (Expected != nullptr ? Expected->GetSize() : FVector2());
    return Pictures;
}

const ATextureAsset* LTestsLibrary::LoadPicture(FTestsData& Data, MEditor& Editor, const FString& File)
{
    if (const TUniquePtr<ATextureAsset>* const Found = Data.Pictures.Find(File))
    {
        return Found->Get();
    }
    TUniquePtr<ATextureAsset>& Picture = Data.Pictures.FindOrAdd(File);
    const TResult<FImage> Image = LFileSystemLibrary::IsFile(File) ? LImageFileLibrary::Load(File) : TResult<FImage>(MakeError("There is no such picture."));
    if (Image.IsOk())
    {
        if (TResult<TUniquePtr<ATextureAsset>> Texture = Editor.GetApplication().GetSubsystem<MRenderer>().CreateTexture(*Image, LPathLibrary::GetFileName(File)); Texture.IsOk())
        {
            Picture = Texture.StealValue();
        }
    }
    return Picture.Get();
}
