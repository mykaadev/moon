#include "Builds/Library/FShareGame.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Library/FProjects.h"
#include "Rendering/MTexture.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "World/FWorldAssetTypes.h"

FShareGameView FShareGame::GetView(MEditor& Editor)
{
    FShareGameView View;
    const FString File = Editor.GetProjectFile();
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(File);
    if (Project.IsOk())
    {
        View.Title = Project->GetTitle();
        View.Facts = DescribeGame(Editor, *Project);
        const TSharedPtr<MTexture> Icon = Project->Icon.IsValid() ? FAssetThumbnails::FindPicture(Editor, Project->Icon) : nullptr;
        View.IconId = Icon.IsValid() ? Icon->GetUITextureId() : 0;
    }
    else
    {
        View.Title = Editor.GetProjectName();
        View.Facts = Project.GetError().Message;
    }
    View.Steps = FEditorBuilds::GetShareSteps(Editor);
    for (FShareStep& Step : View.Steps)
    {
        if (Step.State == EShareState::Running)
        {
            AddProgress(Step, Editor);
        }
        else if (Step.State == EShareState::Failed)
        {
            View.Errors = FEditorBuilds::GetErrors(Editor);
            if (View.Errors.IsEmpty())
            {
                View.Errors.Add(Step.Note);
            }
            Step.Note = "Stopped here";
            View.Fix = FEditorBuilds::GetShareFix(Editor);
        }
    }
    const FString Directory = FPath::GetDirectory(File);
    View.CommandLine = FString::Format("Build.bat --project \"{}\" --share", Directory);
    View.bBuilding = FEditorBuilds::IsBuilding(Editor);
    View.bShared = FFileSystem::IsDirectory(MProjectBuildTask::GetShareFolder(Directory));
    return View;
}

void FShareGame::AddProgress(FShareStep& Step, const MEditor& Editor)
{
    Step.Seconds = Editor.GetApplication().GetRunSeconds() - Step.StartedAt;
    const MProjectBuildTask* const Task = FEditorBuilds::GetTask(Editor);
    const FBuildSteps Steps = Task != nullptr ? Task->GetSteps() : FBuildSteps();
    Step.Note = Step.Name == "Build" && Steps.Total > 0 ? FString::Format("{} of {} files", Steps.Done, Steps.Total) : Step.Description;
}

FString FShareGame::DescribeGame(const MEditor& Editor, const FProjectDescriptor& Project)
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
