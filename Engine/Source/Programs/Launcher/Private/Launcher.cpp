#include "Launcher.h"

#include "Application/Application.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Platform/PlatformPaths.h"
#include "Platform/PlatformShell.h"
#include "ProjectDescriptor.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

static constexpr FLogCategory LogLauncher{"Launcher"};

MLauncher::MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath)
    : EngineDirectory(InEngineDirectory), SettingsPath(InSettingsPath)
{
}

void MLauncher::OnStart(MApplication& /*Application*/)
{
    if (!SettingsPath.IsEmpty())
    {
        Settings = FLauncherSettings::Load(SettingsPath);
    }
    if (Settings.RecentProjects.IsEmpty())
    {
        AddProjectsNextToEngine();
    }
    RefreshProjects();
    if (!Projects.IsEmpty())
    {
        SelectedProject = 0;
    }

    const TResult<TArray<FProjectTemplate>> FoundTemplates = FProjectTemplate::FindAll(FPath::Combine(EngineDirectory, "Templates"));
    if (FoundTemplates.IsOk())
    {
        Templates = FoundTemplates.GetValue();
    }
    else
    {
        ShowError(FoundTemplates.GetError().Message);
    }

    NewProjectFolder = GetDefaultNewProjectFolder();
    FLog::Info(LogLauncher, "The engine folder is '{}'.", EngineDirectory);
}

void MLauncher::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    TakeDialogResults();
    if (OpenTask.IsValid())
    {
        const bool bWasBuilding = OpenTask->IsBuilding();
        OpenTask->Update();
        RefreshLogLines();
        if (bWasBuilding && !OpenTask->IsBuilding())
        {
            if (OpenTask->GetState() == MOpenProjectTask::EState::Failed)
            {
                FailedProjectDirectory = OpenTask->GetProjectDirectory();
                FUI::Notify(EUINotify::Error, OpenTask->GetStatus());
            }
            else if (OpenTask->GetState() == MOpenProjectTask::EState::Launched)
            {
                FailedProjectDirectory.Clear();
                FUI::Notify(EUINotify::Success, OpenTask->GetStatus());
            }
        }
    }

    FUI::BeginFullWindow("Launcher");
    const bool bCompact = FUI::GetAvailableSize().X < FUI::Scaled(CompactSidebarBelowWidth);
    const FVector2 Available = FUI::GetAvailableSize();

    FUI::BeginPanel("Sidebar", {FUI::Scaled(bCompact ? CompactSidebarWidth : SidebarWidth), Available.Y}, EUISurface::Chrome, false);
    DrawSidebar(Application, bCompact);
    FUI::EndPanel();

    FUI::SameLine(0.0f);
    FUI::BeginPanel("Main", {0.0f, Available.Y}, EUISurface::Base, false);
    switch (View)
    {
    case EView::Projects:   DrawProjectsView(Application); break;
    case EView::NewProject: DrawNewProjectView(Application); break;
    case EView::Templates:  DrawTemplatesView(); break;
    }
    FUI::EndPanel();
    FUI::EndFullWindow();
}

void MLauncher::OnShutdown(MApplication& /*Application*/)
{
    if (IsBuilding())
    {
        OpenTask->Cancel();
    }
}

void MLauncher::DrawSidebar(MApplication& /*Application*/, bool bCompact)
{
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView BuildName = "Debug";
#elif ENGINE_BUILD_DEVELOPMENT
    static constexpr FStringView BuildName = "Development";
#else
    static constexpr FStringView BuildName = "Shipping";
#endif

    FUI::Space(4.0f);
    if (bCompact)
    {
        FUI::Icon(EUIIcon::Moon, EUITone::Accent);
    }
    else
    {
        FUI::Icon(EUIIcon::Moon, EUITone::Accent);
        FUI::SameLine(6.0f);
        FUI::Heading("Moon");
        FUI::Text(FString::Format("Engine · {}", BuildName), EUITone::Faint);
    }
    FUI::Space(14.0f);

    struct FNavEntry
    {
        EUIIcon Icon;
        FStringView Label;
        EView Target;
    };
    static constexpr FNavEntry Entries[] = {
        {EUIIcon::Folder, "Projects", EView::Projects},
        {EUIIcon::NewProject, "New Project", EView::NewProject},
        {EUIIcon::Template, "Templates", EView::Templates},
    };
    for (const FNavEntry& Entry : Entries)
    {
        const bool bSelected = View == Entry.Target;
        if (bCompact ? FUI::IconButton(Entry.Icon, Entry.Label, bSelected ? EUIButton::Secondary : EUIButton::Ghost) : FUI::NavItem(Entry.Icon, Entry.Label, bSelected))
        {
            View = Entry.Target;
        }
    }
    const bool bOpenDocs = bCompact ? FUI::IconButton(EUIIcon::Documentation, "Documentation") : FUI::NavItem(EUIIcon::Documentation, "Documentation", false);
    if (!bCompact)
    {
        FUI::Tooltip("Opens the engine documentation in your Markdown viewer.");
    }
    if (bOpenDocs)
    {
        if (const TResult<void> Opened = FPlatformShell::OpenFile(FPath::Combine(EngineDirectory, "Docs/README.md")); Opened.IsError())
        {
            ShowError(Opened.GetError().Message);
        }
    }

    if (!bCompact)
    {
        FUI::Space(18.0f);
        FUI::SectionLabel("Engine");
        FUI::TextMono(ShortenPath(EngineDirectory), EUITone::Faint);
        FUI::Tooltip(EngineDirectory);
    }
}

void MLauncher::DrawProjectsView(MApplication& Application)
{
    FUI::Space(4.0f);
    FUI::Title("Projects");
    FUI::SameLine(8.0f);
    FUI::Badge(FString::Format("{}", Projects.Num()), EUITone::Faint);

    // Search on the left; the actions on the right
    const float Spacing = FUI::GetItemSpacing().X;
    const float ActionsWidth = FUI::GetButtonWidth("Open Other...", EUIIcon::FolderOpen) + FUI::GetButtonWidth("New Project", EUIIcon::Plus) + Spacing * 2.0f;
    FUI::SetNextWidth(FMath::Max(FUI::Scaled(140.0f), FUI::GetAvailableSize().X - ActionsWidth));
    FUI::SearchBox("ProjectSearch", Search, "Search projects");
    FUI::SameLine();
    {
        const FUIDisabledScope Disabled(OpenProjectDialog.IsOpen() || IsBuilding());
        if (FUI::Button("Open Other...", EUIButton::Secondary, EUIIcon::FolderOpen))
        {
            OpenProjectDialog.OpenFile(Application, "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder());
        }
    }
    FUI::SameLine();
    if (FUI::Button("New Project", EUIButton::Primary, EUIIcon::Plus))
    {
        View = EView::NewProject;
    }
    FUI::Space(6.0f);

    // Each panel is followed by the item spacing, so the heights leave room for it
    const FVector2 Available = FUI::GetAvailableSize();
    const float Gap = FUI::GetItemSpacing().Y;
    const bool bHasOutput = OpenTask.IsValid();
    const float OutputHeight = bHasOutput ? FMath::Max(Available.Y * 0.34f, FUI::Scaled(140.0f)) : FUI::Scaled(64.0f);
    const float TopHeight = Available.Y - OutputHeight - Gap * 2.0f;
    const bool bStacked = Available.X < FUI::Scaled(StackedDetailsBelowWidth);

    if (bStacked)
    {
        DrawProjectList({Available.X, (TopHeight - Gap) * 0.45f});
        DrawProjectDetails({Available.X, (TopHeight - Gap) * 0.55f});
    }
    else
    {
        const float DetailsPixels = FUI::Scaled(DetailsWidth);
        DrawProjectList({Available.X - DetailsPixels - FUI::Scaled(8.0f), TopHeight});
        FUI::SameLine(8.0f);
        DrawProjectDetails({DetailsPixels, TopHeight});
    }
    DrawOutput({Available.X, OutputHeight});
}

void MLauncher::DrawProjectList(FVector2 Size)
{
    FUI::BeginPanel("ProjectList", Size, EUISurface::Panel);
    if (Projects.IsEmpty())
    {
        FUI::Space(8.0f);
        FUI::TextWrapped("No projects yet. Create one with New Project, or open an existing .project file with Open Other.", EUITone::Muted);
        FUI::EndPanel();
        return;
    }

    static constexpr FUIColumn Columns[] = {{"Project", 0.0f, 1.0f}, {"Status", 128.0f, 0.0f}};
    if (FUI::BeginTable("Projects", Columns))
    {
        int32 Shown = 0;
        for (int32 Index = 0; Index < Projects.Num(); ++Index)
        {
            const FProjectEntry& Project = Projects[Index];
            if (!Search.IsEmpty() && !Project.Name.Contains(Search, ECaseSensitivity::Insensitive))
            {
                continue;
            }
            ++Shown;

            FUI::TableRow();
            FUI::TableColumn();
            if (FUI::SelectableRow(Project.File, Index == SelectedProject, 44.0f))
            {
                SelectedProject = Index;
            }
            if (FUI::WasDoubleClicked() && Project.bExists && !IsBuilding())
            {
                OpenProject(Project.File);
            }

            FUI::InitialsTile(GetInitials(Project.Name), GetTileColor(Project.Name), 28.0f);
            FUI::SameLine(8.0f);
            FUI::BeginGroup();
            FUI::Heading(Project.Name);
            FUI::TextMono(ShortenPath(Project.Directory), EUITone::Faint);
            FUI::EndGroup();
            FUI::Tooltip(Project.File);

            FUI::TableColumn();
            const FProjectStatus Status = GetStatus(Project);
            FUI::Badge(Status.Text, Status.Tone);
        }
        FUI::EndTable();
        if (Shown == 0)
        {
            FUI::Text(FString::Format("No project matches \"{}\".", Search), EUITone::Faint);
        }
    }
    FUI::EndPanel();
}

void MLauncher::DrawProjectDetails(FVector2 Size)
{
    FUI::BeginPanel("Details", Size, EUISurface::Panel);
    const FProjectEntry* const Project = GetSelectedProject();
    if (Project == nullptr)
    {
        FUI::Space(8.0f);
        FUI::TextWrapped("Select a project to see its details.", EUITone::Faint);
        FUI::EndPanel();
        return;
    }

    FUI::InitialsTile(GetInitials(Project->Name), GetTileColor(Project->Name), 48.0f);
    FUI::SameLine(10.0f);
    FUI::Title(Project->Name);
    FUI::Space(2.0f);
    FUI::TextWrapped(Project->Description.IsEmpty() ? FStringView("No description.") : FStringView(Project->Description), EUITone::Muted);
    FUI::Space(6.0f);

    if (FUI::BeginProperties("ProjectProperties"))
    {
        FUI::Property("Id");
        FUI::TextMono(Project->Id.IsEmpty() ? FStringView("-") : FStringView(Project->Id));
        FUI::Property("Version");
        FUI::Text(Project->Version.IsEmpty() ? FStringView("-") : FStringView(Project->Version));
        FUI::Property("Startup data");
        FUI::Text(Project->bHasStartupData ? "Yes" : "None", Project->bHasStartupData ? EUITone::Normal : EUITone::Faint);
        FUI::Property("Folder");
        FUI::TextMono(ShortenPath(Project->Directory));
        FUI::Tooltip(Project->Directory);
        FUI::EndProperties();
    }
    FUI::Space();

    FUI::SectionLabel("Build configuration");
    int32 Configuration = 1;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (Settings.BuildConfiguration == Configurations[Index])
        {
            Configuration = Index;
        }
    }
    static constexpr FStringView ConfigurationTips[] = {
        "Sanitizers on: slow, but catches memory bugs.",
        "Optimized, with checks and debug UI.",
        "What players get: no debug UI and no checks.",
    };
    {
        const FUIDisabledScope Disabled(IsBuilding());
        if (FUI::Segmented("Configuration", Configurations, Configuration, ConfigurationTips))
        {
            Settings.BuildConfiguration = FString(Configurations[Configuration]);
            SaveSettings();
        }
    }
    FUI::Space(6.0f);

    if (!Project->bExists)
    {
        FUI::Message(EUITone::Warning, "The project file was moved or deleted. Remove it from the list, or open it again with Open Other.");
    }
    else
    {
        const FUIDisabledScope Disabled(IsBuilding());
        if (FUI::WideButton(IsBuilding() ? "Building..." : "Build & Run", EUIButton::Primary, EUIIcon::Play))
        {
            OpenProject(Project->File);
        }
    }
    {
        const FUIDisabledScope Disabled(true);
        (void)FUI::WideButton("Open in Editor", EUIButton::Secondary, EUIIcon::Maximize);
    }
    FUI::Tooltip("The editor arrives in roadmap step 6.");
    {
        const FUIDisabledScope Disabled(IsBuilding());
        if (FUI::WideButton("Remove from List", EUIButton::Ghost, EUIIcon::Close))
        {
            FUI::OpenConfirm("RemoveProject");
        }
    }
    if (FUI::ConfirmDialog("RemoveProject", FString::Format("Remove {} from the list?", Project->Name),
            "The launcher forgets the project. Its files stay where they are, and Open Other brings it back.", "Remove", EUIButton::Danger)
        == EUIConfirm::Confirmed)
    {
        RemoveSelectedProject();
        FUI::EndPanel();
        return;
    }

    if (Project->bExists)
    {
        FUI::Space();
        FUI::CommandLine(GetBuildCommand(*Project));
    }
    FUI::EndPanel();
}

void MLauncher::DrawOutput(FVector2 Size)
{
    FUI::BeginPanel("Output", Size, EUISurface::Panel);
    if (!OpenTask.IsValid())
    {
        FUI::PanelHeader("Output");
        FUI::Text("Build & Run builds the project first; the build output appears here.", EUITone::Faint);
        FUI::EndPanel();
        return;
    }

    FUI::PanelHeader("Output", OpenTask->GetStatus());
    switch (OpenTask->GetState())
    {
    case MOpenProjectTask::EState::Building: FUI::Badge("Building", EUITone::Accent); break;
    case MOpenProjectTask::EState::Launched: FUI::Badge("Game started", EUITone::Ok); break;
    case MOpenProjectTask::EState::Failed:   FUI::Badge("Build failed", EUITone::Error); break;
    case MOpenProjectTask::EState::Canceled: FUI::Badge("Canceled", EUITone::Warning); break;
    }
    if (IsBuilding())
    {
        FUI::SameLine();
        if (FUI::Button("Cancel Build", EUIButton::Danger, EUIIcon::Cancel))
        {
            OpenTask->Cancel();
        }
    }

    FUI::BeginLog("BuildLog", {0.0f, 0.0f});
    for (const FString& Line : LogLines)
    {
        EUITone Tone = EUITone::Normal;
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
        FUI::LogLine(Line, Tone);
    }
    FUI::EndLog(true);
    FUI::EndPanel();
}

void MLauncher::DrawNewProjectView(MApplication& Application)
{
    FUI::Space(4.0f);
    if (FUI::Button("Projects", EUIButton::Ghost, EUIIcon::Undo))
    {
        View = EView::Projects;
    }
    FUI::SameLine(10.0f);
    FUI::Title("New Project");
    FUI::Space(6.0f);

    if (Templates.IsEmpty())
    {
        FUI::Message(EUITone::Error, FString::Format("No templates found in '{}/Templates'.", EngineDirectory));
        return;
    }

    const FVector2 Available = FUI::GetAvailableSize();
    const bool bStacked = Available.X < FUI::Scaled(StackedDetailsBelowWidth);
    const float FormWidth = bStacked ? Available.X : Available.X * 0.58f;

    FUI::BeginPanel("Form", {FormWidth, bStacked ? Available.Y * 0.62f : Available.Y}, EUISurface::Panel);
    FUI::SectionLabel("Template");
    for (int32 Index = 0; Index < Templates.Num(); ++Index)
    {
        if (FUI::Card(Templates[Index].Name, Templates[Index].Name, Templates[Index].Description, Index == SelectedTemplate))
        {
            SelectedTemplate = Index;
        }
    }
    FUI::Space();

    const TResult<void> NameCheck = FProjectDescriptor::ValidateName(NewProjectName);
    if (FUI::BeginProperties("NewProjectForm"))
    {
        FUI::Property("Name");
        FUI::TextField("Name", NewProjectName, "MyGame");
        FUI::Property("Folder");
        const float BrowseWidth = FUI::MeasureText("Browse...") + FUI::Scaled(40.0f);
        FUI::SetNextWidth(-BrowseWidth);
        FUI::TextField("Folder", NewProjectFolder, "", EUIFont::Mono);
        FUI::SameLine(4.0f);
        {
            const FUIDisabledScope Disabled(ChooseFolderDialog.IsOpen());
            if (FUI::Button("Browse...", EUIButton::Secondary, EUIIcon::Folder))
            {
                ChooseFolderDialog.OpenFolder(Application, NewProjectFolder);
            }
        }
        FUI::Property("Description");
        FUI::TextField("Description", NewProjectDescription, "Optional: what the game is about");
        FUI::EndProperties();
    }
    FUI::Space(6.0f);
    if (NewProjectName.IsEmpty())
    {
        FUI::Text("Letters, digits and underscores, starting with a letter.", EUITone::Faint);
    }
    else if (NameCheck.IsError())
    {
        FUI::Message(EUITone::Error, NameCheck.GetError().Message);
    }
    else
    {
        FUI::Message(EUITone::Ok, FString::Format("Creates {}", ShortenPath(FPath::Combine(NewProjectFolder, NewProjectName))));
    }
    FUI::Space();
    {
        const FUIDisabledScope Disabled(NameCheck.IsError() || NewProjectFolder.IsEmpty());
        if (FUI::Button("Create Project", EUIButton::Primary, EUIIcon::Plus))
        {
            CreateProject();
        }
    }
    FUI::SameLine();
    if (FUI::Button("Cancel"))
    {
        View = EView::Projects;
    }
    FUI::EndPanel();

    if (!bStacked)
    {
        FUI::SameLine(8.0f);
    }
    else
    {
        FUI::Space(6.0f);
    }
    FUI::BeginPanel("Preview", {0.0f, 0.0f}, EUISurface::Panel);
    FUI::PanelHeader("Will create");
    const FString Name = NewProjectName.IsEmpty() ? FString("MyGame") : NewProjectName;
    FUI::TextMono(FString::Format("{}/\n  {}.project\n  CMakeLists.txt\n  CMakePresets.json\n  Content/\n  Source/{}/\n    CMakeLists.txt\n    Private/{}Game.cpp", Name, Name, Name, Name), EUITone::Muted);
    FUI::Space();
    FUI::CommandLine(GetCreateCommand());
    FUI::EndPanel();
}

void MLauncher::DrawTemplatesView()
{
    FUI::Space(4.0f);
    FUI::Title("Templates");
    FUI::TextWrapped(FString::Format("New projects are copies of a folder in '{}'. Add a folder there to add a template.", ShortenPath(FPath::Combine(EngineDirectory, "Templates"))), EUITone::Muted);
    FUI::Space();
    for (int32 Index = 0; Index < Templates.Num(); ++Index)
    {
        if (FUI::Card(Templates[Index].Name, Templates[Index].Name, Templates[Index].Description, false))
        {
            SelectedTemplate = Index;
            View = EView::NewProject;
        }
        FUI::Tooltip("Start a new project from this template.");
    }
}

void MLauncher::OpenProject(FStringView ProjectFile)
{
    if (IsBuilding())
    {
        return;
    }
    TResult<TUniquePtr<MOpenProjectTask>> Task = MOpenProjectTask::Create(EngineDirectory, ProjectFile, Settings.BuildConfiguration);
    if (Task.IsError())
    {
        ShowError(Task.GetError().Message);
        return;
    }
    OpenTask = Task.StealValue();
    LogLines.Clear();
    LogLength = 0;
    RefreshLogLines();

    Settings.AddRecentProject(ProjectFile);
    SaveSettings();
    RefreshProjects();
    SelectedProject = 0;
}

void MLauncher::CreateProject()
{
    const FString Folder = FPath::Normalize(NewProjectFolder);
    const TResult<FString> ProjectFile = Templates[SelectedTemplate].CreateProject(NewProjectName, Folder, EngineDirectory);
    if (ProjectFile.IsError())
    {
        ShowError(ProjectFile.GetError().Message);
        return;
    }

    if (!NewProjectDescription.IsEmpty())
    {
        TResult<FProjectDescriptor> Descriptor = FProjectDescriptor::Load(ProjectFile.GetValue());
        if (Descriptor.IsOk())
        {
            Descriptor->Description = NewProjectDescription;
            if (const TResult<void> Saved = Descriptor->Save(ProjectFile.GetValue()); Saved.IsError())
            {
                ShowError(Saved.GetError().Message);
            }
        }
    }

    Settings.AddRecentProject(ProjectFile.GetValue());
    Settings.LastNewProjectFolder = Folder;
    SaveSettings();
    RefreshProjects();
    SelectedProject = 0;
    FUI::Notify(EUINotify::Success, FString::Format("Created {}. Press Build & Run to play it.", NewProjectName));
    NewProjectName.Clear();
    NewProjectDescription.Clear();
    View = EView::Projects;
}

void MLauncher::RemoveSelectedProject()
{
    const FProjectEntry* const Project = GetSelectedProject();
    if (Project == nullptr)
    {
        return;
    }
    Settings.RemoveRecentProject(Project->File);
    SaveSettings();
    RefreshProjects();
    SelectedProject = Projects.IsEmpty() ? IndexNone : 0;
}

void MLauncher::AddProjectsNextToEngine()
{
    const FString ProjectsFolder = FPath::Normalize(FPath::Combine(EngineDirectory, "../Projects"));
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
            Settings.AddRecentProject(ProjectFile);
        }
    }
}

void MLauncher::RefreshProjects()
{
    Projects.Clear();
    for (const FString& File : Settings.RecentProjects)
    {
        FProjectEntry Project;
        Project.File = File;
        Project.Directory = FPath::GetDirectory(File);
        Project.bExists = FFileSystem::IsFile(File);
        Project.Name = FPath::GetBaseFileName(File);
        if (Project.bExists)
        {
            const TResult<FProjectDescriptor> Descriptor = FProjectDescriptor::Load(File);
            if (Descriptor.IsOk())
            {
                Project.Name = Descriptor->Name;
                Project.Description = Descriptor->Description;
                Project.Id = Descriptor->Id.ToString();
                Project.Version = Descriptor->Version;
                Project.bHasStartupData = Descriptor->StartupData.IsValid();
            }
        }
        Projects.Add(MoveTemp(Project));
    }
    if (!Projects.IsValidIndex(SelectedProject))
    {
        SelectedProject = Projects.IsEmpty() ? IndexNone : 0;
    }
}

void MLauncher::RefreshLogLines()
{
    if (!OpenTask.IsValid() || OpenTask->GetLog().Len() == LogLength)
    {
        return;
    }
    const FString& Log = OpenTask->GetLog();
    LogLength = Log.Len();
    LogLines = Log.Split("\n", true);
}

void MLauncher::SaveSettings()
{
    if (SettingsPath.IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = Settings.Save(SettingsPath); Saved.IsError())
    {
        ShowError(Saved.GetError().Message);
    }
}

void MLauncher::TakeDialogResults()
{
    if (const TOptional<FString> File = OpenProjectDialog.TakeResult())
    {
        OpenProject(File.GetValue());
    }
    if (const TOptional<FString> Folder = ChooseFolderDialog.TakeResult())
    {
        NewProjectFolder = FPath::Normalize(Folder.GetValue());
    }
    if (const TOptional<FString> Error = OpenProjectDialog.TakeError())
    {
        ShowError(Error.GetValue());
    }
    if (const TOptional<FString> Error = ChooseFolderDialog.TakeError())
    {
        ShowError(FString::Format("{} Type the folder path instead.", Error.GetValue()));
    }
}

void MLauncher::ShowError(FStringView Text)
{
    FLog::Warning(LogLauncher, "{}", Text);
    FUI::Notify(EUINotify::Error, Text);
}

MLauncher::FProjectStatus MLauncher::GetStatus(const FProjectEntry& Project) const
{
    if (!Project.bExists)
    {
        return {"Folder not found", EUITone::Warning};
    }
    if (IsBuilding() && OpenTask->GetProjectDirectory() == Project.Directory)
    {
        return {"Building...", EUITone::Accent};
    }
    if (FailedProjectDirectory == Project.Directory)
    {
        return {"Build failed", EUITone::Error};
    }
    const FString Executable = FPath::Combine(Project.Directory, FString::Format("Binaries/{}/{}", Settings.BuildConfiguration, Project.Name));
    if (FFileSystem::IsFile(Executable) || FFileSystem::IsFile(Executable + ".exe"))
    {
        return {FString::Format("Built · {}", Settings.BuildConfiguration), EUITone::Ok};
    }
    return {"Not built", EUITone::Faint};
}

FString MLauncher::GetBuildCommand(const FProjectEntry& Project) const
{
    return FString::Format("{} {} --project {} --run", ShortenPath(FPath::Combine(EngineDirectory, "Build.sh")), Settings.BuildConfiguration, ShortenPath(Project.Directory));
}

FString MLauncher::GetCreateCommand() const
{
    const FString Launcher = ShortenPath(FPath::Combine(EngineDirectory, FString::Format("Binaries/{}/Launcher", Settings.BuildConfiguration)));
    const FStringView Template = Templates.IsValidIndex(SelectedTemplate) ? FStringView(Templates[SelectedTemplate].Name) : FStringView("Blank");
    const FString Name = NewProjectName.IsEmpty() ? FString("MyGame") : NewProjectName;
    return FString::Format("{} -NewProject={} -Location={} -Template={}", Launcher, Name, ShortenPath(NewProjectFolder), Template);
}

FString MLauncher::ShortenPath(FStringView Path) const
{
    const FString Root = FPath::Normalize(FPath::Combine(EngineDirectory, ".."));
    const FString Prefix = Root + "/";
    if (Path.StartsWith(Prefix))
    {
        return FString(Path.RightChop(Prefix.Len()));
    }
    return FString(Path);
}

FString MLauncher::GetDefaultNewProjectFolder() const
{
    if (!Settings.LastNewProjectFolder.IsEmpty() && FFileSystem::IsDirectory(Settings.LastNewProjectFolder))
    {
        return Settings.LastNewProjectFolder;
    }
    const FString NextToEngine = FPath::Normalize(FPath::Combine(EngineDirectory, "../Projects"));
    if (FFileSystem::IsDirectory(NextToEngine))
    {
        return NextToEngine;
    }
    return FPlatformPaths::GetHomeDirectory();
}

bool MLauncher::IsBuilding() const
{
    return OpenTask.IsValid() && OpenTask->IsBuilding();
}

const MLauncher::FProjectEntry* MLauncher::GetSelectedProject() const
{
    return Projects.IsValidIndex(SelectedProject) ? &Projects[SelectedProject] : nullptr;
}

FColor MLauncher::GetTileColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x2C4A7A, 0x4A3A1C, 0x2E5A48, 0x4A2E5A, 0x5A2E36, 0x2E4F5A};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 6]);
}

FString MLauncher::GetInitials(FStringView Name)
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
