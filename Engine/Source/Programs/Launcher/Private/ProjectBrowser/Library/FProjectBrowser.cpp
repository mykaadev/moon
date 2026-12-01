#include "ProjectBrowser/Library/FProjectBrowser.h"

#include "FileSystem/FFileSystem.h"
#include "FileSystem/FPath.h"
#include "Platform/FPlatformPaths.h"
#include "Platform/FPlatformShell.h"
#include "ProjectBrowser/Library/FLauncherSettingsFile.h"
#include "Projects/Library/FProjects.h"

#include <chrono>
#include <ctime>

static constexpr FLogCategory LogLauncher{"Launcher"};

void FProjectBrowser::Start(FProjectBrowserData& Data, FStringView EngineDirectory, FStringView SettingsPath)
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
}

void FProjectBrowser::Stop(FProjectBrowserData& Data)
{
    CancelBuild(Data);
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
    if (Data.OpenTask->GetState() == MProjectBuildTask::EState::Failed)
    {
        Data.FailedProjectDirectory = Data.OpenTask->GetProjectDirectory();
        Data.Notices.Add({EUINotify::Error, Data.OpenTask->GetStatus()});
        return false;
    }
    if (Data.OpenTask->GetState() == MProjectBuildTask::EState::Launched)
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
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (Data.Settings.BuildConfiguration == Configurations[Index])
        {
            return Index;
        }
    }
    return 1;
}

void FProjectBrowser::SetConfiguration(FProjectBrowserData& Data, int32 Index)
{
    if (Index < 0 || Index >= 3 || IsBuilding(Data))
    {
        return;
    }
    Data.Settings.BuildConfiguration = FString(Configurations[Index]);
    SaveSettings(Data);
}

void FProjectBrowser::OpenProject(FProjectBrowserData& Data, FStringView ProjectFile, MProjectBuildTask::ETarget Target)
{
    if (IsBuilding(Data))
    {
        return;
    }
    // Shipping builds are for players and have no editor, so the editor opens from a Development build
    const bool bEditor = Target == MProjectBuildTask::ETarget::Editor;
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

    FLauncherSettingsFile::AddRecentProject(Data.Settings, ProjectFile, GetUnixSeconds());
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
    Data.OpenProjectDialog.OpenFile(Application, "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder(Data));
}

void FProjectBrowser::LocateSelectedProject(FProjectBrowserData& Data, MApplication& Application)
{
    const FProjectEntry* const Project = GetSelectedProject(Data);
    if (Project == nullptr)
    {
        return;
    }
    Data.LocatingProjectFile = Project->File;
    Data.OpenProjectDialog.OpenFile(Application, "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder(Data));
}

void FProjectBrowser::BrowseNewProjectFolder(FProjectBrowserData& Data, MApplication& Application)
{
    if (!Data.ChooseFolderDialog.IsOpen())
    {
        Data.ChooseFolderDialog.OpenFolder(Application, Data.NewProjectFolder);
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

    FLauncherSettingsFile::AddRecentProject(Data.Settings, ProjectFile.GetValue(), GetUnixSeconds());
    Data.Settings.LastNewProjectFolder = Folder;
    SaveSettings(Data);
    RefreshProjects(Data);
    Data.SelectedProject = 0;

    // Output says what happened, in place of the last build's log
    Data.OpenTask.Reset();
    Data.LogLines.Clear();
    Data.LogLength = 0;
    Data.OutputNote = FString::Format("Created {} in {}. Press Build & Run to play it.", Data.NewProjectName, ShortenPath(Data, FPath::GetDirectory(ProjectFile.GetValue())));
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
    if (const TResult<void> Opened = FPlatformShell::OpenFile(FPath::Combine(Data.EngineDirectory, "Docs/README.md")); Opened.IsError())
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
        return {"Folder not found", EUITone::Warning};
    }
    if (IsBuilding(Data) && Data.OpenTask->GetProjectDirectory() == Project.Directory)
    {
        return {"Building\xE2\x80\xA6", EUITone::Accent};
    }
    if (Data.FailedProjectDirectory == Project.Directory)
    {
        return {"Build failed", EUITone::Error};
    }
    const FString Executable = FPath::Combine(Project.Directory, FString::Format("Binaries/{}/{}", Data.Settings.BuildConfiguration, Project.Name));
    if (FFileSystem::IsFile(Executable) || FFileSystem::IsFile(Executable + ".exe"))
    {
        return {FString::Format("Built · {}", Data.Settings.BuildConfiguration), EUITone::Ok};
    }
    return {"Not built", EUITone::Faint};
}

TResult<void> FProjectBrowser::ValidateNewProject(const FProjectBrowserData& Data)
{
    if (Data.NewProjectName.IsEmpty())
    {
        return MakeError("Enter a name.");
    }
    if (const TResult<void> NameCheck = FProjects::ValidateName(Data.NewProjectName); NameCheck.IsError())
    {
        return NameCheck;
    }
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

FOutputView FProjectBrowser::GetOutput(const FProjectBrowserData& Data)
{
    // The header: the state in its tone, and the progress
    FOutputView Output;
    if (Data.OpenTask.IsValid())
    {
        Output.Progress = GetBuildProgress(Data);
        Output.bCanCancel = IsBuilding(Data);
        switch (Data.OpenTask->GetState())
        {
        case MProjectBuildTask::EState::Building:
            Output.State = FString::Format("Building {} ({})\xE2\x80\xA6", FPath::GetFileName(Data.OpenTask->GetProjectDirectory()), Data.OpenTask->GetConfiguration());
            Output.StateTone = EUITone::Normal;
            break;
        case MProjectBuildTask::EState::Succeeded:
        case MProjectBuildTask::EState::Launched:
            Output.State = Data.OpenTask->GetTarget() == MProjectBuildTask::ETarget::Editor ? "Build succeeded \xC2\xB7 editor started" : "Build succeeded \xC2\xB7 game started";
            Output.StateTone = EUITone::Ok;
            Output.BarTone = EUITone::Ok;
            Output.Progress = 1.0f;
            break;
        case MProjectBuildTask::EState::Failed:
            Output.State = "Build failed";
            Output.StateTone = EUITone::Error;
            Output.BarTone = EUITone::Error;
            break;
        case MProjectBuildTask::EState::Canceled:
            Output.State = "Canceled";
            Output.StateTone = EUITone::Warning;
            Output.BarTone = EUITone::Warning;
            break;
        }
    }

    // The lines, each in the tone of what it tells; a note while there are none
    if (!Data.OpenTask.IsValid() || Data.LogLines.IsEmpty())
    {
        if (Data.OutputNote.IsEmpty())
        {
            Output.Lines.Add({"Opening a project builds it first; the build output appears here.", EUITone::Faint});
        }
        else
        {
            Output.Lines.Add({Data.OutputNote, EUITone::Ok});
        }
    }
    for (const FString& Line : Data.LogLines)
    {
        EUITone Tone = EUITone::Muted;
        if (Line.StartsWith("> ") || Line.StartsWith("$ "))
        {
            Tone = EUITone::Accent;
        }
        else if (Line.Contains("error", ECaseSensitivity::Insensitive) || Line.Contains("failed", ECaseSensitivity::Insensitive))
        {
            Tone = EUITone::Error;
        }
        else if (Line.Contains("warning", ECaseSensitivity::Insensitive))
        {
            Tone = EUITone::Warning;
        }
        else if (Line.Contains("succeeded", ECaseSensitivity::Insensitive) || Line.StartsWith("Started") || Line.StartsWith("Imported"))
        {
            Tone = EUITone::Ok;
        }
        else if (Line.StartsWith("["))
        {
            Tone = EUITone::Normal;
        }
        Output.Lines.Add({Line, Tone});
    }
    return Output;
}

FString FProjectBrowser::GetBuildCommand(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    return FString::Format("{} {} --project {} --run", ShortenPath(Data, FPath::Combine(Data.EngineDirectory, "Build.sh")), Data.Settings.BuildConfiguration, ShortenPath(Data, Project.Directory));
}

FString FProjectBrowser::GetCreateCommand(const FProjectBrowserData& Data)
{
    const FString Launcher = ShortenPath(Data, FPath::Combine(Data.EngineDirectory, FString::Format("Binaries/{}/Launcher", Data.Settings.BuildConfiguration)));
    const FStringView Template = Data.Templates.IsValidIndex(Data.SelectedTemplate) ? FStringView(Data.Templates[Data.SelectedTemplate].Name) : FStringView("Blank");
    const FString Name = Data.NewProjectName.IsEmpty() ? FString("MyGame") : Data.NewProjectName;
    return FString::Format("{} -NewProject={} -Location={} -Template={}", Launcher, Name, FPath::Normalize(Data.NewProjectFolder), Template);
}

FString FProjectBrowser::GetNewProjectTree(const FProjectBrowserData& Data)
{
    const FString Name = Data.NewProjectName.IsEmpty() ? FString("MyGame") : Data.NewProjectName;
    return FString::Format(
        "{0}/\n"
        "\xE2\x94\x9C\xE2\x94\x80 {0}.project\n"
        "\xE2\x94\x9C\xE2\x94\x80 CMakeLists.txt\n"
        "\xE2\x94\x9C\xE2\x94\x80 CMakePresets.json\n"
        "\xE2\x94\x9C\xE2\x94\x80 Content/\n"
        "\xE2\x94\x94\xE2\x94\x80 Source/{0}/\n"
        "   \xE2\x94\x9C\xE2\x94\x80 CMakeLists.txt\n"
        "   \xE2\x94\x94\xE2\x94\x80 Private/M{0}Game.cpp   class M{0}Game",
        Name);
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
    Lines.Add({FString::Format("GCC {}.{} \xC2\xB7 {}", __GNUC__, __GNUC_MINOR__, Reflection), bReflection});
    Lines.Add({FString::Format("CMake {} \xC2\xB7 {}", LAUNCHER_CMAKE_VERSION, LAUNCHER_CMAKE_GENERATOR), true});
    Lines.Add({FString(LAUNCHER_HAS_CCACHE ? "ccache found" : "ccache not found"), LAUNCHER_HAS_CCACHE != 0});
    return Lines;
}

FStringView FProjectBrowser::GetBuildName()
{
#if ENGINE_BUILD_DEBUG
    return "Debug";
#elif ENGINE_BUILD_DEVELOPMENT
    return "Development";
#else
    return "Shipping";
#endif
}

FString FProjectBrowser::ShortenPath(const FProjectBrowserData& Data, FStringView Path)
{
    const FString Root = FPath::Normalize(FPath::Combine(Data.EngineDirectory, ".."));
    const FString Prefix = Root + "/";
    if (Path.StartsWith(Prefix))
    {
        return FString(Path.RightChop(Prefix.Len()));
    }
    return FString(Path);
}

FString FProjectBrowser::FormatOpenedTime(int64 OpenedAt)
{
    if (OpenedAt <= 0)
    {
        return "\xE2\x80\x94";
    }

    // Days are counted in local time, so "Yesterday" means the calendar day before today
    const std::time_t Opened = static_cast<std::time_t>(OpenedAt);
    const std::time_t Now = static_cast<std::time_t>(GetUnixSeconds());
    std::tm OpenedLocal{};
    std::tm NowLocal{};
    localtime_r(&Opened, &OpenedLocal);
    localtime_r(&Now, &NowLocal);
    OpenedLocal.tm_hour = 12;
    NowLocal.tm_hour = 12;
    const int64 Days = static_cast<int64>(std::difftime(std::mktime(&NowLocal), std::mktime(&OpenedLocal)) / 86400.0 + 0.5);
    std::tm Clock{};
    localtime_r(&Opened, &Clock);
    if (Days <= 0)
    {
        return FString::Format("Today, {:02}:{:02}", Clock.tm_hour, Clock.tm_min);
    }
    if (Days == 1)
    {
        return "Yesterday";
    }
    if (Days < 14)
    {
        return FString::Format("{} days ago", Days);
    }
    if (Days < 60)
    {
        return FString::Format("{} weeks ago", Days / 7);
    }
    return FString::Format("{} months ago", Days / 30);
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

FString FProjectBrowser::GetInitials(FStringView Name)
{
    FString Initials;
    for (int32 Index = 0; Index < Name.Len() && Initials.Len() < 2; ++Index)
    {
        const char Character = Name[Index];
        const bool bUpper = Character >= 'A' && Character <= 'Z';
        if (Index == 0 || bUpper)
        {
            Initials.AppendChar(Character);
        }
    }
    return Initials.ToUpper();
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
            const TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(File);
            if (Descriptor.IsOk())
            {
                Project.Name = Descriptor->Name;
                Project.Description = Descriptor->Description;
                Project.Id = Descriptor->Id.ToString();
                Project.Version = Descriptor->Version;
                Project.bHasStartupData = Descriptor->StartupData.IsValid();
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
            OpenProject(Data, File.GetValue());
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
    Data.Notices.Add({EUINotify::Error, FString(Text)});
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

float FProjectBrowser::GetBuildProgress(const FProjectBrowserData& Data)
{
    // The newest "[step/steps]" line of the build tool tells how far it got
    for (int32 Index = Data.LogLines.Num() - 1; Index >= 0; --Index)
    {
        const FStringView Line = Data.LogLines[Index];
        const int32 Slash = Line.Find("/");
        const int32 Close = Line.Find("]");
        if (!Line.StartsWith("[") || Slash == IndexNone || Close == IndexNone || Slash > Close)
        {
            continue;
        }
        const TOptional<int64> Step = Line.Mid(1, Slash - 1).ToInt64();
        const TOptional<int64> Steps = Line.Mid(Slash + 1, Close - Slash - 1).ToInt64();
        if (Step.IsSet() && Steps.IsSet() && Steps.GetValue() > 0)
        {
            return static_cast<float>(Step.GetValue()) / static_cast<float>(Steps.GetValue());
        }
    }
    return 0.0f;
}

int64 FProjectBrowser::GetUnixSeconds()
{
    return static_cast<int64>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}