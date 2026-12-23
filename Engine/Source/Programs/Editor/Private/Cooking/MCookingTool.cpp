#include "Cooking/MCookingTool.h"

#include "Application/MApplication.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Jobs/MJobSystem.h"
#include "MEditor.h"
#include "Rendering/MRenderAssets.h"
#include "Tasks/Library/FEditorTasks.h"

MCookingTool::MCookingTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
}

void MCookingTool::Update()
{
    const bool bRunning = !Waiting.IsEmpty();
    for (const FAssetId Id : Editor.GetApplication().GetSubsystem<MAssetLoader>().TakeUncooked())
    {
        Waiting.AddUnique(Id);
    }
    if (bRunning || !StartNext())
    {
        return;
    }
    Done = 0;
    FEditorTask Task;
    Task.Text = "Cooking meshes";
    Task.Update = [this](FEditorTask& Running)
    {
        return Advance(Running);
    };
    FEditorTasks::Start(Editor, MoveTemp(Task));
}

bool MCookingTool::StartNext()
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    while (!Waiting.IsEmpty() && Registry.FindAsset(Waiting[0]) == nullptr)
    {
        Waiting.RemoveAt(0);
    }
    if (Waiting.IsEmpty())
    {
        return false;
    }
    MJobSystem& Jobs = Editor.GetApplication().GetSubsystem<MJobSystem>();
    Report = MakeShared<TOptional<TResult<FCook::FReport>>>();
    Job = Jobs.Start(1, 1,
        [Written = Report, &Jobs, File = Registry.FindAsset(Waiting[0])->File,
            Folder = FCookedFile::GetDirectory(Registry.GetContentDirectory())](int32, int32, int32)
        {
            Written->Emplace(FCook::CookModel(File, Folder, Jobs));
        });
    return true;
}

bool MCookingTool::Advance(FEditorTask& Task)
{
    Task.Done = Done;
    Task.Total = Done + Waiting.Num();
    if (!MJobSystem::IsDone(Job))
    {
        return true;
    }

    // One that cannot be cooked is cut each time it loads, and the others still get their files
    if (Report->GetValue().IsError())
    {
        Task.Error = Report->GetValue().GetError().Message;
    }
    else
    {
        Editor.GetApplication().GetSubsystem<MRenderAssets>().ReloadMesh(Waiting[0]);
    }
    Waiting.RemoveAt(0);
    ++Done;
    return StartNext();
}
