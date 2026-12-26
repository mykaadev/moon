#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Launcher/ProjectBrowser/Libraries/LLauncherSettingsFileLibrary.h"
#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserTextLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "Platform/Objects/MWindow.h"
#include "ProjectBuild/Libraries/LProjectCodeLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "Rendering/Objects/MRenderer.h"

static constexpr FLogCategory LogLauncher = FLogCategory("Launcher");

void LProjectBrowserLibrary::Start(FProjectBrowserData& Data, FStringView EngineDirectory, FStringView SettingsPath, FStringView ProjectFile)
{
    Data.EngineDirectory = FString(EngineDirectory);
    Data.SettingsPath = FString(SettingsPath);
    Data.OutputLines = {FOutputLine("A project with C++ is built before it opens; the build output appears here.", EUITone::Faint)};
    if (!Data.SettingsPath.IsEmpty())
    {
        Data.Settings = LLauncherSettingsFileLibrary::Load(Data.SettingsPath);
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
    LLogLibrary::Info(LogLauncher, "The engine folder is '{}'.", Data.EngineDirectory);
    if (!ProjectFile.IsEmpty())
    {
        OpenProject(Data, ProjectFile, EBuildTarget::Editor);
    }
}

bool LProjectBrowserLibrary::Update(FProjectBrowserData& Data, const MSettingRegistry& Settings)
{
    TakeDialogResults(Data);
    if (!Data.OpenTask.IsValid())
    {
        return false;
    }
    const bool bWasBuilding = Data.OpenTask->IsBuilding();
    Data.OpenTask->Update();
    TakeLogLines(Data);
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
        const TResult<FString> Opened = LProjectCodeLibrary::Open(Settings, ProjectFile);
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
        LLogLibrary::Info(LogLauncher, "{} The Launcher closes.", Data.OpenTask->GetStatus());
        return true;
    }
    return false;
}

TArray<FBrowserNotice> LProjectBrowserLibrary::TakeNotices(FProjectBrowserData& Data)
{
    TArray<FBrowserNotice> Notices = MoveTemp(Data.Notices);
    Data.Notices.Clear();
    return Notices;
}

void LProjectBrowserLibrary::SetView(FProjectBrowserData& Data, EBrowserView NewView)
{
    // Template folders may have changed since the last look
    if (NewView != Data.View && (NewView == EBrowserView::NewProject || NewView == EBrowserView::Templates))
    {
        RefreshTemplates(Data);
    }
    Data.View = NewView;
}

void LProjectBrowserLibrary::SelectProject(FProjectBrowserData& Data, int32 Index)
{
    Data.SelectedProject = Data.Projects.IsValidIndex(Index) ? Index : IndexNone;
}

void LProjectBrowserLibrary::LoadPictures(FProjectBrowserData& Data, MRenderer& Renderer)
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

void LProjectBrowserLibrary::LoadPicture(FProjectBrowserData& Data, MRenderer& Renderer, const FString& File)
{
    if (File.IsEmpty() || Data.Pictures.Contains(File))
    {
        return;
    }

    // A picture that cannot be read is not tried again; what shows it draws something else
    TUniquePtr<ATextureAsset>& Picture = Data.Pictures.FindOrAdd(File);
    const TResult<FImage> Image = LImageFileLibrary::Load(File);
    if (Image.IsError())
    {
        LLogLibrary::Warning(LogLauncher, "{}", Image.GetError().Message);
        return;
    }
    TResult<TUniquePtr<ATextureAsset>> Texture = Renderer.CreateTexture(Image.GetValue(), LPathLibrary::GetFileName(File));
    if (Texture.IsError())
    {
        LLogLibrary::Warning(LogLauncher, "{}", Texture.GetError().Message);
        return;
    }
    Picture = Texture.StealValue();
}

void LProjectBrowserLibrary::SelectTemplate(FProjectBrowserData& Data, int32 Index)
{
    if (Data.Templates.IsValidIndex(Index))
    {
        Data.SelectedTemplate = Index;
    }
}

void LProjectBrowserLibrary::SetSearch(FProjectBrowserData& Data, FStringView Search)
{
    Data.Search = FString(Search);
}

void LProjectBrowserLibrary::SetNewProjectName(FProjectBrowserData& Data, FStringView Name)
{
    Data.NewProjectName = FString(Name);
}

void LProjectBrowserLibrary::SetNewProjectFolder(FProjectBrowserData& Data, FStringView Folder)
{
    Data.NewProjectFolder = FString(Folder);
}

void LProjectBrowserLibrary::SetNewProjectDescription(FProjectBrowserData& Data, FStringView Description)
{
    Data.NewProjectDescription = FString(Description);
}

bool LProjectBrowserLibrary::IsShown(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    return LTextSearchLibrary::Matches(Data.Search, {Project.Name});
}

int32 LProjectBrowserLibrary::GetConfiguration(const FProjectBrowserData& Data)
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

void LProjectBrowserLibrary::SetConfiguration(FProjectBrowserData& Data, int32 Index)
{
    if (!TArrayView<const FStringView>(MProjectBuildTask::Configurations).IsValidIndex(Index) || IsBuilding(Data))
    {
        return;
    }
    Data.Settings.BuildConfiguration = FString(MProjectBuildTask::Configurations[Index]);
    SaveSettings(Data);
}

void LProjectBrowserLibrary::OpenProject(FProjectBrowserData& Data, FStringView ProjectFile, EBuildTarget Target)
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
    // A canceled Open Code in IDE leaves its project here, and this build is another
    Data.CodeProjectFile.Clear();
    Data.OutputLines.Clear();
    TakeLogLines(Data);

    LLauncherSettingsFileLibrary::AddRecentProject(Data.Settings, ProjectFile, LSystemLibrary::GetUnixSeconds());
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = 0;
}

void LProjectBrowserLibrary::OpenOther(FProjectBrowserData& Data, MApplication& Application)
{
    if (Data.OpenProjectDialog.IsOpen() || IsBuilding(Data))
    {
        return;
    }
    Data.LocatingProjectFile.Clear();
    Data.OpenProjectDialog.OpenFile(Application.GetSubsystem<MWindow>(), "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder(Data));
}

void LProjectBrowserLibrary::LocateSelectedProject(FProjectBrowserData& Data, MApplication& Application)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr)
    {
        return;
    }
    Data.LocatingProjectFile = Project->File;
    Data.OpenProjectDialog.OpenFile(Application.GetSubsystem<MWindow>(), "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder(Data));
}

void LProjectBrowserLibrary::BrowseNewProjectFolder(FProjectBrowserData& Data, MApplication& Application)
{
    if (!Data.ChooseFolderDialog.IsOpen())
    {
        Data.ChooseFolderDialog.OpenFolder(Application.GetSubsystem<MWindow>(), Data.NewProjectFolder);
    }
}

void LProjectBrowserLibrary::CancelBuild(FProjectBrowserData& Data)
{
    if (IsBuilding(Data))
    {
        Data.OpenTask->Cancel();
    }
}

void LProjectBrowserLibrary::CreateProject(FProjectBrowserData& Data)
{
    if (IsBuilding(Data))
    {
        return;
    }
    const FString Folder = LPathLibrary::Normalize(Data.NewProjectFolder);
    const TResult<FString> ProjectFile = LProjectsLibrary::CreateFromTemplate(Data.Templates[Data.SelectedTemplate], Data.NewProjectName, Folder, Data.EngineDirectory);
    if (ProjectFile.IsError())
    {
        ShowError(Data, ProjectFile.GetError().Message);
        return;
    }

    if (!Data.NewProjectDescription.IsEmpty())
    {
        TResult<FProjectDescriptor> Descriptor = LProjectsLibrary::LoadDescriptor(ProjectFile.GetValue());
        if (Descriptor.IsOk())
        {
            Descriptor->Description = Data.NewProjectDescription;
            if (const TResult<void> Saved = LProjectsLibrary::SaveDescriptor(*Descriptor, ProjectFile.GetValue()); Saved.IsError())
            {
                ShowError(Data, Saved.GetError().Message);
            }
        }
    }

    LLauncherSettingsFileLibrary::AddRecentProject(Data.Settings, ProjectFile.GetValue(), LSystemLibrary::GetUnixSeconds());
    Data.Settings.LastNewProjectFolder = Folder;
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = 0;

    // Output says what happened, in place of the last build's log
    Data.OpenTask.Reset();
    const FString Created = FString::Format("Created {} in {}. Press Open in Editor to start.", Data.NewProjectName, LProjectBrowserTextLibrary::ShortenPath(Data, LPathLibrary::GetDirectory(ProjectFile.GetValue())));
    Data.OutputLines = {FOutputLine(Created, EUITone::Ok)};
    Data.NewProjectName = "MyGame";
    Data.NewProjectDescription.Clear();
    Data.View = EBrowserView::Projects;
}

void LProjectBrowserLibrary::RemoveSelectedProject(FProjectBrowserData& Data)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr)
    {
        return;
    }
    LLauncherSettingsFileLibrary::RemoveRecentProject(Data.Settings, Project->File);
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = Data.Projects.IsEmpty() ? IndexNone : 0;
}

void LProjectBrowserLibrary::OpenSelectedCode(FProjectBrowserData& Data)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr || !Project->bExists || IsBuilding(Data))
    {
        return;
    }
    TResult<TUniquePtr<MProjectBuildTask>> Task = LProjectCodeLibrary::Start(Data.EngineDirectory, Project->File);
    if (Task.IsError())
    {
        ShowError(Data, Task.GetError().Message);
        return;
    }
    Data.CodeProjectFile = Project->File;
    Data.OpenTask = Task.StealValue();
    Data.OutputLines.Clear();
    TakeLogLines(Data);
}

void LProjectBrowserLibrary::ShowSelectedInFolder(FProjectBrowserData& Data)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr || !Project->bExists)
    {
        return;
    }
    if (const TResult<void> Opened = LPlatformShellLibrary::OpenFile(Project->Directory); Opened.IsError())
    {
        ShowError(Data, Opened.GetError().Message);
    }
}

void LProjectBrowserLibrary::OpenDocumentation(FProjectBrowserData& Data)
{
    if (const TResult<void> Opened = LPlatformShellLibrary::OpenUrl(LBuildLibrary::DocumentationUrl); Opened.IsError())
    {
        ShowError(Data, Opened.GetError().Message);
    }
}

bool LProjectBrowserLibrary::IsBuilding(const FProjectBrowserData& Data)
{
    return Data.OpenTask.IsValid() && Data.OpenTask->IsBuilding();
}

bool LProjectBrowserLibrary::IsChoosingProject(const FProjectBrowserData& Data)
{
    return Data.OpenProjectDialog.IsOpen();
}

bool LProjectBrowserLibrary::IsChoosingFolder(const FProjectBrowserData& Data)
{
    return Data.ChooseFolderDialog.IsOpen();
}

const FProjectEntry* LProjectBrowserLibrary::GetSelectedProject(const FProjectBrowserData& Data)
{
    return Data.Projects.IsValidIndex(Data.SelectedProject) ? &Data.Projects[Data.SelectedProject] : nullptr;
}

FProjectStatus LProjectBrowserLibrary::GetStatus(const FProjectBrowserData& Data, const FProjectEntry& Project)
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
    const FString Executable = LPathLibrary::Combine(Project.Directory, FString::Format("Binaries/{}/{}", Data.Settings.BuildConfiguration, LPlatformPathsLibrary::GetExecutableFileName(Project.Name)));
    if (LFileSystemLibrary::IsFile(Executable))
    {
        return FProjectStatus(FString::Format("Built · {}", Data.Settings.BuildConfiguration), EUITone::Ok);
    }
    return FProjectStatus("Not built", EUITone::Faint);
}

TResult<void> LProjectBrowserLibrary::ValidateNewProject(const FProjectBrowserData& Data)
{
    if (Data.NewProjectName.IsEmpty())
    {
        return MakeError("Enter a name.");
    }
    ENGINE_RETURN_IF_ERROR(LProjectsLibrary::ValidateNewName(Data.NewProjectName));
    for (const FProjectEntry& Project : Data.Projects)
    {
        if (Project.Name.ToLower() == Data.NewProjectName.ToLower())
        {
            return MakeError("You already have a project called {}.", Project.Name);
        }
    }
    if (LFileSystemLibrary::IsDirectory(LPathLibrary::Combine(Data.NewProjectFolder, Data.NewProjectName)))
    {
        return MakeError("There is already a folder named {} in that folder.", Data.NewProjectName);
    }
    return {};
}

void LProjectBrowserLibrary::RefreshProjects(FProjectBrowserData& Data)
{
    Data.Projects.Clear();
    for (const FString& File : Data.Settings.RecentProjects)
    {
        FProjectEntry Project;
        Project.File = File;
        Project.Directory = LPathLibrary::GetDirectory(File);
        Project.bExists = LFileSystemLibrary::IsFile(File);
        Project.Name = LPathLibrary::GetBaseFileName(File);
        Project.OpenedAt = Data.Settings.OpenedTimes.FindRef(File);
        if (Project.bExists)
        {
            Project.bHasCode = LProjectsLibrary::HasCode(Project.Directory);
            const TResult<FProjectDescriptor> Descriptor = LProjectsLibrary::LoadDescriptor(File);
            if (Descriptor.IsOk())
            {
                Project.Name = Descriptor->Name;
                Project.Description = Descriptor->Description;
                Project.Id = Descriptor->Id.ToString();
                Project.Version = Descriptor->Version;
                Project.bHasStartupScene = Descriptor->StartupScene.IsValid();
                Project.IconFile = LAssetFileLibrary::FindFile(LPathLibrary::Combine(Project.Directory, "Content"), Descriptor->Icon);
            }
        }
        Data.Projects.Add(MoveTemp(Project));
    }
    if (!Data.Projects.IsValidIndex(Data.SelectedProject))
    {
        Data.SelectedProject = Data.Projects.IsEmpty() ? IndexNone : 0;
    }
}

void LProjectBrowserLibrary::RefreshTemplates(FProjectBrowserData& Data)
{
    const TResult<TArray<FProjectTemplate>> Found = LProjectsLibrary::FindTemplates(LPathLibrary::Combine(Data.EngineDirectory, "Templates"));
    if (Found.IsError())
    {
        ShowError(Data, Found.GetError().Message);
        return;
    }
    Data.Templates = Found.GetValue();
    Data.SelectedTemplate = LMathLibrary::Clamp(Data.SelectedTemplate, 0, LMathLibrary::Max(Data.Templates.Num() - 1, 0));
}

void LProjectBrowserLibrary::TakeLogLines(FProjectBrowserData& Data)
{
    for (const FString& Line : Data.OpenTask->TakeNewLines())
    {
        if (Line.IsEmpty())
        {
            continue;
        }
        if (Data.OutputLines.Num() >= FProjectBrowserData::MaxOutputLines)
        {
            Data.OutputLines.RemoveAt(0);
        }
        Data.OutputLines.Add(FOutputLine(Line, LProjectBrowserTextLibrary::GetLineTone(Line)));
    }
}

void LProjectBrowserLibrary::AddProjectsNextToEngine(FProjectBrowserData& Data)
{
    const FString ProjectsFolder = LPathLibrary::Normalize(LPathLibrary::Combine(Data.EngineDirectory, "../Projects"));
    const TResult<TArray<FString>> Folders = LFileSystemLibrary::ListDirectories(ProjectsFolder);
    if (Folders.IsError())
    {
        return;
    }
    for (const FString& Folder : Folders.GetValue())
    {
        const FString ProjectFile = LPathLibrary::Combine(Folder, FString::Format("{}.{}", LPathLibrary::GetFileName(Folder), FProjectDescriptor::FileExtension));
        if (LFileSystemLibrary::IsFile(ProjectFile))
        {
            LLauncherSettingsFileLibrary::AddRecentProject(Data.Settings, ProjectFile, 0);
        }
    }
}

void LProjectBrowserLibrary::TakeDialogResults(FProjectBrowserData& Data)
{
    if (const TOptional<FString> File = Data.OpenProjectDialog.TakeResult())
    {
        // A located project takes the place of the missing one in the list, without building it
        if (!Data.LocatingProjectFile.IsEmpty())
        {
            const int64 OpenedAt = Data.Settings.OpenedTimes.FindRef(Data.LocatingProjectFile);
            LLauncherSettingsFileLibrary::RemoveRecentProject(Data.Settings, Data.LocatingProjectFile);
            LLauncherSettingsFileLibrary::AddRecentProject(Data.Settings, File.GetValue(), OpenedAt);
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
        Data.NewProjectFolder = LPathLibrary::Normalize(Folder.GetValue());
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

void LProjectBrowserLibrary::SaveSettings(FProjectBrowserData& Data)
{
    if (Data.SettingsPath.IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = LLauncherSettingsFileLibrary::Save(Data.Settings, Data.SettingsPath); Saved.IsError())
    {
        ShowError(Data, Saved.GetError().Message);
    }
}

void LProjectBrowserLibrary::ShowError(FProjectBrowserData& Data, FStringView Text)
{
    LLogLibrary::Warning(LogLauncher, "{}", Text);
    Data.Notices.Add(FBrowserNotice(EUINotify::Error, FString(Text)));
}

FString LProjectBrowserLibrary::GetDefaultNewProjectFolder(const FProjectBrowserData& Data)
{
    if (!Data.Settings.LastNewProjectFolder.IsEmpty() && LFileSystemLibrary::IsDirectory(Data.Settings.LastNewProjectFolder))
    {
        return Data.Settings.LastNewProjectFolder;
    }
    const FString NextToEngine = LPathLibrary::Normalize(LPathLibrary::Combine(Data.EngineDirectory, "../Projects"));
    if (LFileSystemLibrary::IsDirectory(NextToEngine))
    {
        return NextToEngine;
    }
    return LPlatformPathsLibrary::GetHomeDirectory();
}

TArray<FToolchainLine> LProjectBrowserLibrary::GetToolchain()
{
    TArray<FToolchainLine> Lines;
    Lines.Add(FToolchainLine(FString::Format("Clang {}.{}", __clang_major__, __clang_minor__), true));
    return Lines;
}

uint64 LProjectBrowserLibrary::GetIconId(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    const TUniquePtr<ATextureAsset>* const Icon = Data.Pictures.Find(Project.IconFile);
    return Icon != nullptr && Icon->IsValid() ? (*Icon)->GetUITextureId() : 0;
}

FColor LProjectBrowserLibrary::GetTileColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x2C4A7A, 0x4A3A1C, 0x2E5A48, 0x4A2E5A, 0x5A2E36, 0x2E4F5A};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 6]);
}
