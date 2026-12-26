#include "Editor/Builds/Libraries/LShareGameLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/Builds/Libraries/LEditorBuildsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

void LShareGameLibrary::ReadProject(FShareGameView& View, const MEditor& Editor)
{
    const FString File = Editor.GetProjectFile();
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(File);
    if (Project.IsOk())
    {
        View.Title = Project->GetTitle();
        View.Facts = DescribeGame(Editor, *Project);
        View.Icon = Project->Icon;
    }
    else
    {
        View.Title = Editor.GetProjectName();
        View.Facts = Project.GetError().Message;
        View.Icon = FAssetId();
    }
    const FString Directory = LPathLibrary::GetDirectory(File);
    View.CommandLine = FString::Format("Build.bat --project \"{}\" --share", Directory);
    View.bShared = LFileSystemLibrary::IsDirectory(MProjectBuildTask::GetShareFolder(Directory));
}

void LShareGameLibrary::ReadBuild(FShareGameView& View, const MEditor& Editor)
{
    View.bBuilding = LEditorBuildsLibrary::IsBuilding(Editor);
    View.Errors.Clear();
    View.Fix.Clear();
    View.Steps = LEditorBuildsLibrary::GetShareSteps(Editor);
    for (FShareStep& Step : View.Steps)
    {
        if (Step.State == EShareState::Running)
        {
            AddProgress(Step, Editor);
        }
        else if (Step.State == EShareState::Failed)
        {
            View.Errors = LEditorBuildsLibrary::GetErrors(Editor);
            if (View.Errors.IsEmpty())
            {
                View.Errors.Add(Step.Note);
            }
            Step.Note = "Stopped here";
            View.Fix = LEditorBuildsLibrary::GetShareFix(Editor);
        }
    }
}

void LShareGameLibrary::AddProgress(FShareStep& Step, const MEditor& Editor)
{
    Step.Seconds = Editor.GetApplication().GetRunSeconds() - Step.StartedAt;
    const MProjectBuildTask* const Task = LEditorBuildsLibrary::GetTask(Editor);
    const FBuildSteps Steps = Task != nullptr ? Task->GetSteps() : FBuildSteps();
    Step.Note = Step.Name == "Build" && Steps.Total > 0 ? FString::Format("{} of {} files", Steps.Done, Steps.Total) : Step.Description;
}

FString LShareGameLibrary::DescribeGame(const MEditor& Editor, const FProjectDescriptor& Project)
{
    int32 All = 0;
    int32 Shared = 0;
    for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries(FWorldAssetTypes::Scene))
    {
        ++All;
        Shared += Project.HasScene(Entry.Id) ? 1 : 0;
    }
    const FString Scenes = Shared == All ? FString::FormatCount(All, "scene", "scenes") : FString::Format("{} of {} scenes", Shared, All);
    return FString::Format("Version {} \xC2\xB7 {}", Project.Version, Scenes);
}
