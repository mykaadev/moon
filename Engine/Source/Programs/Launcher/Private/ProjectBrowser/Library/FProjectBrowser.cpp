#include "ProjectBrowser/Library/FProjectBrowser.h"

#include "Application/MApplication.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImageFile.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Misc/Library/FBuild.h"
#include "Platform/Library/FPlatformShell.h"
#include "Platform/MWindow.h"
#include "ProjectBrowser/Library/FLauncherSettingsFile.h"
#include "ProjectBrowser/Library/FProjectBrowserText.h"
#include "ProjectBuild/Library/FProjectCode.h"
#include "Projects/Library/FProjects.h"
#include "Rendering/MRenderer.h"

static constexpr FLogCategory LogLauncher = FLogCategory("Launcher");

// The kinds of picture that a project icon can be
static constexpr FStringView IconExtensions[] = {"png", "jpg", "jpeg"};

void FProjectBrowser::Start(FProjectBrowserData& Data, FStringView EngineDirectory, FStringView SettingsPath, FStringView ProjectFile)
{
    Data.EngineDirectory = FString(EngineDirectory);
    Data.SettingsPath = FString(SettingsPath);
    if (!Data.SettingsPath.IsEmpty())
    {
        Data.Settings = FLauncherSettingsFile::Load(Data.SettingsPath);
    }
    if (Data.Settings.RecentProjects.IsEmpty())
    {
        AddProjectsNextToEngine(Data);
    }
    RefreshProjects(Data);
    if (!Data.Projects.IsEmpty())
    {
        Data.SelectedProject = 0;
    }
    RefreshTemplates(Data);
    Data.NewProjectFolder = GetDefaultNewProjectFolder(Data);
    FLog::Info(LogLauncher, "The engine folder is '{}'.", Data.EngineDirectory);
    if (!ProjectFile.IsEmpty())
    {
        OpenProject(Data, ProjectFile, EBuildTarget::Editor);
    }
}

bool FProjectBrowser::Update(FProjectBrowserData& Data)
{
    TakeDialogResults(Data);
    if (!Data.OpenTask.IsValid())
    {
        return false;
    }
    const bool bWasBuilding = Data.OpenTask->IsBuilding();
    Data.OpenTask->Update();
    RefreshLogLines(Data);
    if (!bWasBuilding || Data.OpenTask->IsBuilding())
    {
        return false;
    }
    if (!Data.CodeProjectFile.IsEmpty())
    {
        // The solution is written: the code editor opens, and the Launcher stays
        const FString ProjectFile = MoveTemp(Data.CodeProjectFile);
        Data.CodeProjectFile.Clear();
        if (Data.OpenTask->GetState() != EBuildState::Succeeded)
        {
            Data.Notices.Add(FBrowserNotice(EUINotify::Error, Data.OpenTask->GetStatus()));
            return false;
        }
        const TResult<FString> Opened = FProjectCode::Open(ProjectFile);
        Data.Notices.Add(Opened.IsOk() ? FBrowserNotice(EUINotify::Success, Opened.GetValue()) : FBrowserNotice(EUINotify::Error, Opened.GetError().Message));
        return false;
    }
    if (Data.OpenTask->GetState() == EBuildState::Failed)
    {
        Data.FailedProjectDirectory = Data.OpenTask->GetProjectDirectory();
        Data.Notices.Add(FBrowserNotice(EUINotify::Error, Data.OpenTask->GetStatus()));
        return false;
    }
    if (Data.OpenTask->GetState() == EBuildState::Launched)
    {
        // The project's program runs on its own; the launcher's work is done
        FLog::Info(LogLauncher, "{} The Launcher closes.", Data.OpenTask->GetStatus());
        return true;
    }
    return false;
}

TArray<FBrowserNotice> FProjectBrowser::TakeNotices(FProjectBrowserData& Data)
{
    TArray<FBrowserNotice> Notices = MoveTemp(Data.Notices);
    Data.Notices.Clear();
    return Notices;
}

void FProjectBrowser::SetView(FProjectBrowserData& Data, EBrowserView NewView)
{
    // Template folders may have changed since the last look
    if (NewView != Data.View && (NewView == EBrowserView::NewProject || NewView == EBrowserView::Templates))
    {
        RefreshTemplates(Data);
    }
    Data.View = NewView;
}

void FProjectBrowser::SelectProject(FProjectBrowserData& Data, int32 Index)
{
    Data.SelectedProject = Data.Projects.IsValidIndex(Index) ? Index : IndexNone;
}

void FProjectBrowser::LoadPictures(FProjectBrowserData& Data, MRenderer& Renderer)
{
    for (const FProjectTemplate& Template : Data.Templates)
    {
        LoadPicture(Data, Renderer, Template.PictureFile);
    }
    for (const FProjectEntry& Project : Data.Projects)
    {
        LoadPicture(Data, Renderer, Project.IconFile);
    }
}

void FProjectBrowser::LoadPicture(FProjectBrowserData& Data, MRenderer& Renderer, const FString& File)
{
    if (File.IsEmpty() || Data.Pictures.Contains(File))
    {
        return;
    }

    // A picture that cannot be read is not tried again; what shows it draws something else
    TUniquePtr<MTexture>& Picture = Data.Pictures.FindOrAdd(File);
    const TResult<FImage> Image = FImageFile::Load(File);
    if (Image.IsError())
    {
        FLog::Warning(LogLauncher, "{}", Image.GetError().Message);
        return;
    }
    TResult<TUniquePtr<MTexture>> Texture = Renderer.CreateTexture(Image.GetValue(), FPath::GetFileName(File));
    if (Texture.IsError())
    {
        FLog::Warning(LogLauncher, "{}", Texture.GetError().Message);
        return;
    }
    Picture = Texture.StealValue();
}

void FProjectBrowser::SelectTemplate(FProjectBrowserData& Data, int32 Index)
{
    if (Data.Templates.IsValidIndex(Index))
    {
        Data.SelectedTemplate = Index;
    }
}

void FProjectBrowser::SetSearch(FProjectBrowserData& Data, FStringView Search)
{
    Data.Search = FString(Search);
}

void FProjectBrowser::SetNewProjectName(FProjectBrowserData& Data, FStringView Name)
{
    Data.NewProjectName = FString(Name);
}

void FProjectBrowser::SetNewProjectFolder(FProjectBrowserData& Data, FStringView Folder)
{
    Data.NewProjectFolder = FString(Folder);
}

void FProjectBrowser::SetNewProjectDescription(FProjectBrowserData& Data, FStringView Description)
{
    Data.NewProjectDescription = FString(Description);
}

bool FProjectBrowser::IsShown(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    return Data.Search.IsEmpty() || Project.Name.Contains(Data.Search, ECaseSensitivity::Insensitive);
}

int32 FProjectBrowser::GetConfiguration(const FProjectBrowserData& Data)
{
    const TArrayView<const FStringView> Names(MProjectBuildTask::Configurations);
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        if (Data.Settings.BuildConfiguration == Names[Index])
        {
            return Index;
        }
    }
    return 1;
}

void FProjectBrowser::SetConfiguration(FProjectBrowserData& Data, int32 Index)
{
    if (!TArrayView<const FStringView>(MProjectBuildTask::Configurations).IsValidIndex(Index) || IsBuilding(Data))
    {
        return;
    }
    Data.Settings.BuildConfiguration = FString(MProjectBuildTask::Configurations[Index]);
    SaveSettings(Data);
}

void FProjectBrowser::OpenProject(FProjectBrowserData& Data, FStringView ProjectFile, EBuildTarget Target)
{
    if (IsBuilding(Data))
    {
        return;
    }
    // Shipping builds have no editor, so the editor opens from a Development build
    const bool bEditor = Target == EBuildTarget::Editor;
    const FString Configuration = bEditor && Data.Settings.BuildConfiguration == "Shipping" ? FString("Development") : Data.Settings.BuildConfiguration;
    TResult<TUniquePtr<MProjectBuildTask>> Task = MProjectBuildTask::Create(Data.EngineDirectory, ProjectFile, Configuration, Target);
    if (Task.IsError())
    {
        ShowError(Data, Task.GetError().Message);
        return;
    }
    Data.OpenTask = Task.StealValue();
    Data.LogLines.Clear();
    Data.LogLength = 0;
    Data.OutputNote.Clear();
    RefreshLogLines(Data);

    FLauncherSettingsFile::AddRecentProject(Data.Settings, ProjectFile, FSystem::GetUnixSeconds());
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = 0;
}

void FProjectBrowser::OpenOther(FProjectBrowserData& Data, MApplication& Application)
{
    if (Data.OpenProjectDialog.IsOpen() || IsBuilding(Data))
    {
        return;
    }
    Data.LocatingProjectFile.Clear();
    Data.OpenProjectDialog.OpenFile(Application.GetSubsystem<MWindow>(), "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder(Data));
}

void FProjectBrowser::LocateSelectedProject(FProjectBrowserData& Data, MApplication& Application)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr)
    {
        return;
    }
    Data.LocatingProjectFile = Project->File;
    Data.OpenProjectDialog.OpenFile(Application.GetSubsystem<MWindow>(), "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder(Data));
}

void FProjectBrowser::BrowseNewProjectFolder(FProjectBrowserData& Data, MApplication& Application)
{
    if (!Data.ChooseFolderDialog.IsOpen())
    {
        Data.ChooseFolderDialog.OpenFolder(Application.GetSubsystem<MWindow>(), Data.NewProjectFolder);
    }
}

void FProjectBrowser::CancelBuild(FProjectBrowserData& Data)
{
    if (IsBuilding(Data))
    {
        Data.OpenTask->Cancel();
    }
}

void FProjectBrowser::CreateProject(FProjectBrowserData& Data)
{
    const FString Folder = FPath::Normalize(Data.NewProjectFolder);
    const TResult<FString> ProjectFile = FProjects::CreateFromTemplate(Data.Templates[Data.SelectedTemplate], Data.NewProjectName, Folder, Data.EngineDirectory);
    if (ProjectFile.IsError())
    {
        ShowError(Data, ProjectFile.GetError().Message);
        return;
    }

    if (!Data.NewProjectDescription.IsEmpty())
    {
        TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(ProjectFile.GetValue());
        if (Descriptor.IsOk())
        {
            Descriptor->Description = Data.NewProjectDescription;
            if (const TResult<void> Saved = FProjects::SaveDescriptor(*Descriptor, ProjectFile.GetValue()); Saved.IsError())
            {
                ShowError(Data, Saved.GetError().Message);
            }
        }
    }

    FLauncherSettingsFile::AddRecentProject(Data.Settings, ProjectFile.GetValue(), FSystem::GetUnixSeconds());
    Data.Settings.LastNewProjectFolder = Folder;
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = 0;

    // Output says what happened, in place of the last build's log
    Data.OpenTask.Reset();
    Data.LogLines.Clear();
    Data.LogLength = 0;
    Data.OutputNote = FString::Format("Created {} in {}. Press Open in Editor to start.", Data.NewProjectName, FProjectBrowserText::ShortenPath(Data, FPath::GetDirectory(ProjectFile.GetValue())));
    Data.NewProjectName = "MyGame";
    Data.NewProjectDescription.Clear();
    Data.View = EBrowserView::Projects;
}

void FProjectBrowser::RemoveSelectedProject(FProjectBrowserData& Data)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr)
    {
        return;
    }
    FLauncherSettingsFile::RemoveRecentProject(Data.Settings, Project->File);
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = Data.Projects.IsEmpty() ? IndexNone : 0;
}

void FProjectBrowser::OpenSelectedCode(FProjectBrowserData& Data)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr || !Project->bExists || IsBuilding(Data))
    {
        return;
    }
    TResult<TUniquePtr<MProjectBuildTask>> Task = FProjectCode::Start(Data.EngineDirectory, Project->File);
    if (Task.IsError())
    {
        ShowError(Data, Task.GetError().Message);
        return;
    }
    Data.CodeProjectFile = Project->File;
    Data.OpenTask = Task.StealValue();
    Data.LogLines.Clear();
    Data.LogLength = 0;
    Data.OutputNote.Clear();
    RefreshLogLines(Data);
}

void FProjectBrowser::ShowSelectedInFolder(FProjectBrowserData& Data)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr || !Project->bExists)
    {
        return;
    }
    if (const TResult<void> Opened = FPlatformShell::OpenFile(Project->Directory); Opened.IsError())
    {
        ShowError(Data, Opened.GetError().Message);
    }
}

void FProjectBrowser::OpenDocumentation(FProjectBrowserData& Data)
{
    if (const TResult<void> Opened = FPlatformShell::OpenUrl(FBuild::DocumentationUrl); Opened.IsError())
    {
        ShowError(Data, Opened.GetError().Message);
    }
}

bool FProjectBrowser::IsBuilding(const FProjectBrowserData& Data)
{
    return Data.OpenTask.IsValid() && Data.OpenTask->IsBuilding();
}

bool FProjectBrowser::IsChoosingProject(const FProjectBrowserData& Data)
{
    return Data.OpenProjectDialog.IsOpen();
}

bool FProjectBrowser::IsChoosingFolder(const FProjectBrowserData& Data)
{
    return Data.ChooseFolderDialog.IsOpen();
}

const FProjectEntry* FProjectBrowser::GetSelectedProject(const FProjectBrowserData& Data)
{
    return Data.Projects.IsValidIndex(Data.SelectedProject) ? &Data.Projects[Data.SelectedProject] : nullptr;
}

FProjectStatus FProjectBrowser::GetStatus(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    if (!Project.bExists)
    {
        return FProjectStatus("Folder not found", EUITone::Warning);
    }
    if (IsBuilding(Data) && Data.OpenTask->GetProjectDirectory() == Project.Directory)
    {
        return FProjectStatus("Building…", EUITone::Accent);
    }
    if (Data.FailedProjectDirectory == Project.Directory)
    {
        return FProjectStatus("Build failed", EUITone::Error);
    }
    if (!Project.bHasCode)
    {
        return FProjectStatus("Ready", EUITone::Ok);
    }
    const FString Executable = FPath::Combine(Project.Directory, FString::Format("Binaries/{}/{}", Data.Settings.BuildConfiguration, FPlatformPaths::GetExecutableFileName(Project.Name)));
    if (FFileSystem::IsFile(Executable))
    {
        return FProjectStatus(FString::Format("Built · {}", Data.Settings.BuildConfiguration), EUITone::Ok);
    }
    return FProjectStatus("Not built", EUITone::Faint);
}

TResult<void> FProjectBrowser::ValidateNewProject(const FProjectBrowserData& Data)
{
    if (Data.NewProjectName.IsEmpty())
    {
        return MakeError("Enter a name.");
    }
    ENGINE_RETURN_IF_ERROR(FProjects::ValidateName(Data.NewProjectName));
    for (const FProjectEntry& Project : Data.Projects)
    {
        if (Project.Name.ToLower() == Data.NewProjectName.ToLower())
        {
            return MakeError("You already have a project called {}.", Project.Name);
        }
    }
    if (FFileSystem::IsDirectory(FPath::Combine(Data.NewProjectFolder, Data.NewProjectName)))
    {
        return MakeError("There is already a folder named {} in that folder.", Data.NewProjectName);
    }
    return {};
}

void FProjectBrowser::RefreshProjects(FProjectBrowserData& Data)
{
    Data.Projects.Clear();
    for (const FString& File : Data.Settings.RecentProjects)
    {
        FProjectEntry Project;
        Project.File = File;
        Project.Directory = FPath::GetDirectory(File);
        Project.bExists = FFileSystem::IsFile(File);
        Project.Name = FPath::GetBaseFileName(File);
        Project.OpenedAt = Data.Settings.OpenedTimes.FindRef(File);
        if (Project.bExists)
        {
            Project.bHasCode = FProjects::HasCode(Project.Directory);
            const TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(File);
            if (Descriptor.IsOk())
            {
                Project.Name = Descriptor->Name;
                Project.Description = Descriptor->Description;
                Project.Id = Descriptor->Id.ToString();
                Project.Version = Descriptor->Version;
                Project.bHasStartupScene = Descriptor->StartupScene.IsValid();
                Project.IconFile = FAssetMetaFile::FindFile(FPath::Combine(Project.Directory, "Content"), Descriptor->Icon, IconExtensions);
            }
        }
        Data.Projects.Add(MoveTemp(Project));
    }
    if (!Data.Projects.IsValidIndex(Data.SelectedProject))
    {
        Data.SelectedProject = Data.Projects.IsEmpty() ? IndexNone : 0;
    }
}

void FProjectBrowser::RefreshTemplates(FProjectBrowserData& Data)
{
    const TResult<TArray<FProjectTemplate>> Found = FProjects::FindTemplates(FPath::Combine(Data.EngineDirectory, "Templates"));
    if (Found.IsError())
    {
        ShowError(Data, Found.GetError().Message);
        return;
    }
    Data.Templates = Found.GetValue();
    Data.SelectedTemplate = FMath::Clamp(Data.SelectedTemplate, 0, FMath::Max(Data.Templates.Num() - 1, 0));
}

void FProjectBrowser::RefreshLogLines(FProjectBrowserData& Data)
{
    if (!Data.OpenTask.IsValid() || Data.OpenTask->GetLog().Len() == Data.LogLength)
    {
        return;
    }
    const FString& Log = Data.OpenTask->GetLog();
    Data.LogLength = Log.Len();
    Data.LogLines = Log.Split("\n", true);
}

void FProjectBrowser::AddProjectsNextToEngine(FProjectBrowserData& Data)
{
    const FString ProjectsFolder = FPath::Normalize(FPath::Combine(Data.EngineDirectory, "../Projects"));
    const TResult<TArray<FString>> Folders = FFileSystem::ListDirectories(ProjectsFolder);
    if (Folders.IsError())
    {
        return;
    }
    for (const FString& Folder : Folders.GetValue())
    {
        const FString ProjectFile = FPath::Combine(Folder, FString::Format("{}.{}", FPath::GetFileName(Folder), FProjectDescriptor::FileExtension));
        if (FFileSystem::IsFile(ProjectFile))
        {
            FLauncherSettingsFile::AddRecentProject(Data.Settings, ProjectFile, 0);
        }
    }
}

void FProjectBrowser::TakeDialogResults(FProjectBrowserData& Data)
{
    if (const TOptional<FString> File = Data.OpenProjectDialog.TakeResult())
    {
        // A located project takes the place of the missing one in the list, without building it
        if (!Data.LocatingProjectFile.IsEmpty())
        {
            const int64 OpenedAt = Data.Settings.OpenedTimes.FindRef(Data.LocatingProjectFile);
            FLauncherSettingsFile::RemoveRecentProject(Data.Settings, Data.LocatingProjectFile);
            FLauncherSettingsFile::AddRecentProject(Data.Settings, File.GetValue(), OpenedAt);
            Data.LocatingProjectFile.Clear();
            SaveSettings(Data);
            RefreshProjects(Data);
            Data.SelectedProject = 0;
        }
        else
        {
            OpenProject(Data, File.GetValue(), EBuildTarget::Editor);
        }
    }
    if (const TOptional<FString> Folder = Data.ChooseFolderDialog.TakeResult())
    {
        Data.NewProjectFolder = FPath::Normalize(Folder.GetValue());
    }
    if (const TOptional<FString> Error = Data.OpenProjectDialog.TakeError())
    {
        ShowError(Data, Error.GetValue());
    }
    if (const TOptional<FString> Error = Data.ChooseFolderDialog.TakeError())
    {
        ShowError(Data, FString::Format("{} Type the folder path instead.", Error.GetValue()));
    }
}

void FProjectBrowser::SaveSettings(FProjectBrowserData& Data)
{
    if (Data.SettingsPath.IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = FLauncherSettingsFile::Save(Data.Settings, Data.SettingsPath); Saved.IsError())
    {
        ShowError(Data, Saved.GetError().Message);
    }
}

void FProjectBrowser::ShowError(FProjectBrowserData& Data, FStringView Text)
{
    FLog::Warning(LogLauncher, "{}", Text);
    Data.Notices.Add(FBrowserNotice(EUINotify::Error, FString(Text)));
}

FString FProjectBrowser::GetDefaultNewProjectFolder(const FProjectBrowserData& Data)
{
    if (!Data.Settings.LastNewProjectFolder.IsEmpty() && FFileSystem::IsDirectory(Data.Settings.LastNewProjectFolder))
    {
        return Data.Settings.LastNewProjectFolder;
    }
    const FString NextToEngine = FPath::Normalize(FPath::Combine(Data.EngineDirectory, "../Projects"));
    if (FFileSystem::IsDirectory(NextToEngine))
    {
        return NextToEngine;
    }
    return FPlatformPaths::GetHomeDirectory();
}

TArray<FToolchainLine> FProjectBrowser::GetToolchain()
{
#if defined(__cpp_impl_reflection)
    static constexpr FStringView Reflection = "reflection on";
    static constexpr bool bReflection = true;
#else
    static constexpr FStringView Reflection = "reflection off";
    static constexpr bool bReflection = false;
#endif
    TArray<FToolchainLine> Lines;
    Lines.Add(FToolchainLine(FString::Format("GCC {}.{} · {}", __GNUC__, __GNUC_MINOR__, Reflection), bReflection));
    return Lines;
}

uint64 FProjectBrowser::GetIconId(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    const TUniquePtr<MTexture>* const Icon = Data.Pictures.Find(Project.IconFile);
    return Icon != nullptr && Icon->IsValid() ? (*Icon)->GetUITextureId() : 0;
}

FColor FProjectBrowser::GetTileColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x2C4A7A, 0x4A3A1C, 0x2E5A48, 0x4A2E5A, 0x5A2E36, 0x2E4F5A};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 6]);
}
