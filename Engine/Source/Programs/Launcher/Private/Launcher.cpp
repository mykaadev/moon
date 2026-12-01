#include "Launcher.h"

#include "Application/Application.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Platform/PlatformPaths.h"
#include "Platform/PlatformShell.h"
#include "ProjectDescriptor.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"

#include <chrono>
#include <ctime>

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

    RefreshTemplates();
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

    // The brand: the moon, the name and the engine's version and build
    FUI::Space(4.0f);
    if (bCompact)
    {
        FUI::Icon(EUIIcon::Moon, EUITone::Accent);
    }
    else
    {
        FUI::Indent(6.0f);
        FUI::TextInFont(FUI::IconText(EUIIcon::Moon), EUIFont::Title, EUITone::Accent);
        FUI::SameLine(10.0f);
        FUI::BeginGroup();
        FUI::Heading("Moon");
        FUI::TextInFont(FString::Format("Engine {} \xC2\xB7 {}", ENGINE_VERSION_TEXT, BuildName), EUIFont::Small, EUITone::Faint);
        FUI::EndGroup();
        FUI::Unindent(6.0f);
    }
    FUI::Space(12.0f);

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
            SetView(Entry.Target);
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
        DrawToolchain();
    }
}

void MLauncher::DrawToolchain()
{
    // The card sits at the bottom of the sidebar
    const float LineHeight = FUI::GetLineHeight(EUIFont::Text) + FUI::GetItemSpacing().Y;
    const float CardHeight = FUI::Scaled(16.0f) + FUI::GetLineHeight(EUIFont::Section) + LineHeight * 3.0f + FUI::GetLineHeight(EUIFont::MonoSmall) + FUI::Scaled(14.0f);
    FUI::Space(FMath::Max(0.0f, FUI::GetAvailableSize().Y - CardHeight - FUI::GetItemSpacing().Y * 2.0f) / FUI::Scaled(1.0f));

    FUI::BeginPanel("Toolchain", {0.0f, CardHeight}, EUISurface::Chrome);
    FUI::SectionLabel("Toolchain");
#if defined(__cpp_impl_reflection)
    static constexpr FStringView Reflection = "reflection on";
#else
    static constexpr FStringView Reflection = "reflection off";
#endif
    struct FToolLine
    {
        FString Text;
        bool bGood;
    };
    const FToolLine Lines[] = {
        {FString::Format("GCC {}.{} \xC2\xB7 {}", __GNUC__, __GNUC_MINOR__, Reflection), FStringView(Reflection) == "reflection on"},
        {FString::Format("CMake {} \xC2\xB7 {}", LAUNCHER_CMAKE_VERSION, LAUNCHER_CMAKE_GENERATOR), true},
        {FString(LAUNCHER_HAS_CCACHE ? "ccache found" : "ccache not found"), LAUNCHER_HAS_CCACHE != 0},
    };
    for (const FToolLine& Line : Lines)
    {
        FUI::Icon(Line.bGood ? EUIIcon::Check : EUIIcon::Warning, Line.bGood ? EUITone::Ok : EUITone::Warning);
        FUI::SameLine(6.0f);
        FUI::Text(Line.Text);
    }
    FUI::Separator();
    FUI::TextInFont(ShortenPath(EngineDirectory), EUIFont::MonoSmall, EUITone::Faint);
    FUI::Tooltip(EngineDirectory);
    FUI::EndPanel();
}

void MLauncher::DrawProjectsView(MApplication& Application)
{
    // One row: the title and the count, then the search and the actions on the right
    static constexpr FStringView OpenOtherLabel = "Open Other\xE2\x80\xA6";
    FUI::Space(4.0f);
    FUI::Title("Projects");
    FUI::SameLine(10.0f);
    FUI::AlignToFields();
    FUI::Text(FString::Format("{}", Projects.Num()), EUITone::Faint);

    const float Spacing = FUI::GetItemSpacing().X;
    const float ActionsWidth = FUI::Scaled(SearchWidth) + FUI::GetButtonWidth(OpenOtherLabel) + FUI::GetButtonWidth("New Project", EUIIcon::Plus) + Spacing * 2.0f;
    FUI::SameLine();
    if (FUI::GetAvailableSize().X < ActionsWidth)
    {
        // A narrow window puts the search and the actions on their own row
        FUI::Space(0.0f);
    }
    FUI::AlignRight(ActionsWidth);
    FUI::SetNextWidth(FUI::Scaled(SearchWidth));
    FUI::SearchBox("ProjectSearch", Search, "Search projects");
    FUI::SameLine();
    {
        const FUIDisabledScope Disabled(OpenProjectDialog.IsOpen() || IsBuilding());
        if (FUI::Button(OpenOtherLabel))
        {
            LocatingProjectFile.Clear();
            OpenProjectDialog.OpenFile(Application, "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder());
        }
    }
    FUI::SameLine();
    if (FUI::Button("New Project", EUIButton::Primary, EUIIcon::Plus))
    {
        SetView(EView::NewProject);
    }
    FUI::Space(6.0f);

    // Each panel is followed by the item spacing, so the heights leave room for it
    const FVector2 Available = FUI::GetAvailableSize();
    const float Gap = FUI::GetItemSpacing().Y;
    const float OutputPixels = FMath::Min(FUI::Scaled(OutputHeight), Available.Y * 0.4f);
    const float TopHeight = Available.Y - OutputPixels - Gap * 2.0f;
    const bool bStacked = Available.X < FUI::Scaled(StackedDetailsBelowWidth);

    if (bStacked)
    {
        DrawProjectList({Available.X, (TopHeight - Gap) * 0.45f});
        DrawProjectDetails(Application, {Available.X, (TopHeight - Gap) * 0.55f});
    }
    else
    {
        const float DetailsPixels = FUI::Scaled(DetailsWidth);
        DrawProjectList({Available.X - DetailsPixels - FUI::Scaled(8.0f), TopHeight});
        FUI::SameLine(8.0f);
        DrawProjectDetails(Application, {DetailsPixels, TopHeight});
    }
    DrawOutput({Available.X, OutputPixels});
}

void MLauncher::DrawProjectList(FVector2 Size)
{
    FUI::BeginPanel("ProjectList", Size, EUISurface::Panel);
    if (Projects.IsEmpty())
    {
        FUI::Space(8.0f);
        FUI::TextWrapped("No projects yet. Create one with New Project, or open an existing .project file with Open Other\xE2\x80\xA6", EUITone::Muted);
        FUI::EndPanel();
        return;
    }

    // Rows only: a picture with initials, the name above the folder, and the status above when it was opened
    static constexpr FUIColumn Columns[] = {{"Project", 0.0f, 1.0f}, {"Status", 150.0f, 0.0f}};
    if (FUI::BeginTable("Projects", Columns, 0.0f, false))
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
            if (FUI::SelectableRow(Project.File, Index == SelectedProject, 40.0f))
            {
                SelectedProject = Index;
            }
            if (FUI::WasDoubleClicked() && Project.bExists && !IsBuilding())
            {
                OpenProject(Project.File);
            }

            FUI::InitialsTile(GetInitials(Project.Name), GetTileColor(Project.Name), 30.0f);
            FUI::SameLine(10.0f);
            FUI::BeginGroup();
            FUI::Heading(Project.Name);
            FUI::TextInFont(ShortenPath(Project.Directory), EUIFont::MonoSmall, EUITone::Faint);
            FUI::EndGroup();
            FUI::Tooltip(Project.File);

            FUI::TableColumn();
            const FProjectStatus Status = GetStatus(Project);
            FUI::AlignRight(FUI::MeasureText(Status.Text, EUIFont::Section) + FUI::Scaled(14.0f));
            FUI::Badge(Status.Text, Status.Tone);
            const FString Opened = FormatOpenedTime(Project.OpenedAt);
            FUI::AlignRight(FUI::MeasureText(Opened, EUIFont::Small));
            FUI::TextInFont(Opened, EUIFont::Small, EUITone::Faint);
        }
        FUI::EndTable();
        if (Shown == 0)
        {
            FUI::Space(16.0f);
            FUI::Text(FString::Format("No project matches \xE2\x80\x9C{}\xE2\x80\x9D.", Search), EUITone::Faint);
        }
    }
    FUI::EndPanel();
}

void MLauncher::DrawProjectDetails(MApplication& Application, FVector2 Size)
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

    DrawProjectPicture(*Project);
    FUI::Heading(Project->Name);
    FUI::TextWrapped(Project->Description.IsEmpty() ? FStringView("No description.") : FStringView(Project->Description), EUITone::Muted);
    FUI::Space(2.0f);

    if (FUI::BeginProperties("ProjectProperties"))
    {
        const FStringView Dash = "\xE2\x80\x94";
        FUI::Property("Id");
        FUI::TextInFont(Project->Id.IsEmpty() ? Dash : FStringView(Project->Id), EUIFont::MonoSmall);
        FUI::Property("Version");
        FUI::Text(Project->Version.IsEmpty() ? Dash : FStringView(Project->Version));
        FUI::Property("Startup data");
        FUI::Text(Project->bHasStartupData ? "Yes" : "None", Project->bHasStartupData ? EUITone::Normal : EUITone::Faint);
        FUI::Property("Folder");
        FUI::TextMono(ShortenPath(Project->Directory));
        FUI::Tooltip(Project->Directory);
        FUI::EndProperties();
    }

    // The configuration takes the whole width, without a label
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
        if (FUI::Segmented("Configuration", Configurations, Configuration, ConfigurationTips, FUI::GetAvailableSize().X))
        {
            Settings.BuildConfiguration = FString(Configurations[Configuration]);
            SaveSettings();
        }
    }

    // Build & Run, or Locate Folder when the project is gone; then the editor and the other actions
    if (!Project->bExists)
    {
        const FUIDisabledScope Disabled(OpenProjectDialog.IsOpen());
        if (FUI::WideButton("Locate Folder\xE2\x80\xA6"))
        {
            LocateSelectedProject(Application);
        }
        FUI::Tooltip("The project file was moved or deleted. Find its .project file, and the list follows it.");
    }
    else
    {
        const FUIDisabledScope Disabled(IsBuilding());
        if (FUI::WideButton(IsBuilding() ? "Building\xE2\x80\xA6" : "Build & Run", EUIButton::Primary, EUIIcon::Play))
        {
            OpenProject(Project->File);
        }
    }
    const float MoreWidth = FUI::GetFieldHeight() + FUI::GetItemSpacing().X;
    {
        const FUIDisabledScope Disabled(true);
        (void)FUI::WideButton("Open in Editor", EUIButton::Secondary, EUIIcon::None, MoreWidth);
    }
    FUI::TagOnLastItem("step 6", EUITone::Agent);
    FUI::Tooltip("The editor arrives in roadmap step 6.");
    FUI::SameLine();
    if (FUI::IconButton(EUIIcon::More, "More actions", EUIButton::Secondary))
    {
        FUI::OpenPopupMenu("ProjectActions");
    }
    if (FUI::BeginPopupMenu("ProjectActions"))
    {
        if (FUI::MenuItem("Show in Folder", "", false, Project->bExists))
        {
            if (const TResult<void> Opened = FPlatformShell::OpenFile(Project->Directory); Opened.IsError())
            {
                ShowError(Opened.GetError().Message);
            }
        }
        if (FUI::MenuItem("Remove from List", "", false, !IsBuilding()))
        {
            FUI::OpenConfirm("RemoveProject");
        }
        FUI::EndPopupMenu();
    }
    if (FUI::ConfirmDialog("RemoveProject", FString::Format("Remove {} from the list?", Project->Name),
            "The launcher forgets the project. Its files stay where they are, and Open Other\xE2\x80\xA6 brings it back.", "Remove", EUIButton::Danger)
        == EUIConfirm::Confirmed)
    {
        RemoveSelectedProject();
        FUI::EndPanel();
        return;
    }

    if (Project->bExists)
    {
        FUI::Space(4.0f);
        FUI::CommandLine(GetBuildCommand(*Project));
    }
    FUI::EndPanel();
}

void MLauncher::DrawProjectPicture(const FProjectEntry& Project)
{
    // A picture area with a faint grid: the project's color in the middle, and a note
    const FUIColors& Colors = FUI::GetStyle().Colors;
    const FUICanvas Canvas("Picture", {FUI::GetAvailableSize().X, FUI::Scaled(100.0f)});
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = FUI::Scaled(4.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Picture, Rounding);
    const FColor GridColor = Colors.Accent.WithAlpha(18);
    const float Cell = FUI::Scaled(24.0f);
    for (float X = Cell; X < Size.X; X += Cell)
    {
        Canvas.Line({X, 0.0f}, {X, Size.Y}, GridColor);
    }
    for (float Y = Cell; Y < Size.Y; Y += Cell)
    {
        Canvas.Line({0.0f, Y}, {Size.X, Y}, GridColor);
    }
    Canvas.StrokeRect(FVector2::Zero(), Size, Colors.LineSoft, 1.0f, Rounding);

    const float Square = FUI::Scaled(22.0f);
    const FVector2 SquareMin{Size.X * 0.46f, Size.Y * 0.52f - Square * 0.5f};
    Canvas.FillRect(SquareMin, SquareMin + FVector2{Square, Square}, Project.bExists ? Colors.Accent : Colors.ControlLine, FUI::Scaled(3.0f));

    const FUIFontScope Small(EUIFont::Small);
    const FStringView Note = Project.bExists ? FStringView("No screenshot yet \xC2\xB7 game thumbnails come later") : FStringView("The folder was moved or deleted");
    Canvas.Text({FUI::Scaled(8.0f), Size.Y - FUI::GetLineHeight(EUIFont::Small) - FUI::Scaled(6.0f)}, Note, Colors.TextFaint);
}

void MLauncher::DrawOutput(FVector2 Size)
{
    FUI::BeginPanel("Output", Size, EUISurface::Field);

    // The header: the name, the state in its color, the progress, and Cancel while a build runs
    FString State = "Idle";
    EUITone StateTone = EUITone::Faint;
    FColor BarColor = FUI::GetStyle().Colors.Accent;
    float Progress = 0.0f;
    if (OpenTask.IsValid())
    {
        Progress = GetBuildProgress();
        switch (OpenTask->GetState())
        {
        case MOpenProjectTask::EState::Building:
            State = FString::Format("Building {} ({})\xE2\x80\xA6", FPath::GetFileName(OpenTask->GetProjectDirectory()), Settings.BuildConfiguration);
            StateTone = EUITone::Normal;
            break;
        case MOpenProjectTask::EState::Launched:
            State = "Build succeeded \xC2\xB7 game started";
            StateTone = EUITone::Ok;
            BarColor = FUI::GetStyle().Colors.Ok;
            Progress = 1.0f;
            break;
        case MOpenProjectTask::EState::Failed:
            State = "Build failed";
            StateTone = EUITone::Error;
            BarColor = FUI::GetStyle().Colors.Error;
            break;
        case MOpenProjectTask::EState::Canceled:
            State = "Canceled";
            StateTone = EUITone::Warning;
            BarColor = FUI::GetStyle().Colors.Warning;
            break;
        }
    }
    FUI::TextInFont("Output", EUIFont::Strong);
    FUI::SameLine(10.0f);
    FUI::Text(State, StateTone);
    FUI::SameLine(10.0f);
    const float CancelWidth = IsBuilding() ? FUI::GetButtonWidth("Cancel Build") + FUI::GetItemSpacing().X : 0.0f;
    {
        const FUICanvas Track("Progress", {FMath::Min(FUI::Scaled(260.0f), FMath::Max(FUI::GetAvailableSize().X - CancelWidth, 1.0f)), FUI::GetLineHeight(EUIFont::Text)});
        const FVector2 TrackSize = Track.GetSize();
        const float Top = (TrackSize.Y - FUI::Scaled(4.0f)) * 0.5f;
        Track.FillRect({0.0f, Top}, {TrackSize.X, Top + FUI::Scaled(4.0f)}, FUI::GetStyle().Colors.LineSoft, FUI::Scaled(2.0f));
        if (Progress > 0.0f)
        {
            Track.FillRect({0.0f, Top}, {TrackSize.X * FMath::Clamp(Progress, 0.0f, 1.0f), Top + FUI::Scaled(4.0f)}, BarColor, FUI::Scaled(2.0f));
        }
    }
    if (IsBuilding())
    {
        FUI::SameLine();
        FUI::AlignRight(FUI::GetButtonWidth("Cancel Build"));
        if (FUI::Button("Cancel Build"))
        {
            OpenTask->Cancel();
        }
    }
    FUI::Separator();

    FUI::BeginLog("BuildLog", {0.0f, 0.0f}, EUILog::Plain);
    if (!OpenTask.IsValid() || LogLines.IsEmpty())
    {
        if (OutputNote.IsEmpty())
        {
            FUI::LogLine("Opening a project builds it first; the build output appears here.", EUITone::Faint);
        }
        else
        {
            FUI::LogLine(OutputNote, EUITone::Ok);
        }
    }
    for (const FString& Line : LogLines)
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
        FUI::LogLine(Line, Tone);
    }
    FUI::EndLog(true);
    FUI::EndPanel();
}

void MLauncher::DrawNewProjectView(MApplication& Application)
{
    FUI::Space(4.0f);
    if (FUI::Button("\xE2\x80\xB9"))
    {
        View = EView::Projects;
    }
    FUI::Tooltip("Back to projects");
    FUI::SameLine(10.0f);
    FUI::Title("New Project");
    FUI::Space(6.0f);

    if (Templates.IsEmpty())
    {
        FUI::Message(EUITone::Error, FString::Format("No templates found in \xE2\x80\x9C{}/Templates\xE2\x80\x9D.", EngineDirectory));
        return;
    }

    FUI::TextInFont("Template", EUIFont::Strong, EUITone::Muted);
    (void)DrawTemplateGrid();
    FUI::Space(8.0f);

    // The form on the left, what it makes on the right; one above the other in a narrow window
    const FVector2 Available = FUI::GetAvailableSize();
    const bool bStacked = Available.X < FUI::Scaled(StackedDetailsBelowWidth);
    const float FormWidth = bStacked ? Available.X : Available.X * 0.55f;
    const TResult<void> Check = ValidateNewProject();

    FUI::BeginPanel("Form", {FormWidth, bStacked ? Available.Y * 0.55f : Available.Y}, EUISurface::Base, false);
    FUI::TextInFont("Name", EUIFont::Strong, EUITone::Muted);
    FUI::TextField("Name", NewProjectName, "MyGame", EUIFont::Text, Check.IsError() ? EUITone::Error : EUITone::Normal);
    if (Check.IsError())
    {
        FUI::Icon(EUIIcon::Error, EUITone::Error);
        FUI::SameLine(6.0f);
        FUI::TextInFont(Check.GetError().Message, EUIFont::Small, EUITone::Error);
    }
    else
    {
        FUI::Icon(EUIIcon::Check, EUITone::Ok);
        FUI::SameLine(6.0f);
        FUI::TextInFont(FString::Format("Becomes the folder, module, executable and the class M{}Game.", NewProjectName), EUIFont::Small, EUITone::Ok);
    }
    FUI::Space(4.0f);

    FUI::TextInFont("Folder", EUIFont::Strong, EUITone::Muted);
    static constexpr FStringView BrowseLabel = "Browse\xE2\x80\xA6";
    FUI::SetNextWidth(FUI::GetAvailableSize().X - FUI::GetButtonWidth(BrowseLabel) - FUI::GetItemSpacing().X);
    FUI::TextField("Folder", NewProjectFolder, "", EUIFont::Mono);
    FUI::SameLine();
    {
        const FUIDisabledScope Disabled(ChooseFolderDialog.IsOpen());
        if (FUI::Button(BrowseLabel))
        {
            ChooseFolderDialog.OpenFolder(Application, NewProjectFolder);
        }
    }
    FUI::Space(4.0f);

    FUI::TextInFont("Description", EUIFont::Strong, EUITone::Muted);
    FUI::SameLine(4.0f);
    FUI::Text("(optional)", EUITone::Faint);
    FUI::TextField("Description", NewProjectDescription, "One line about the game");
    FUI::Space(8.0f);
    {
        const FUIDisabledScope Disabled(Check.IsError() || NewProjectFolder.IsEmpty());
        if (FUI::Button("Create Project", EUIButton::Primary))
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
        FUI::SameLine(16.0f);
    }
    FUI::BeginPanel("Preview", {0.0f, 0.0f}, EUISurface::Base, false);
    FUI::TextInFont("Will create", EUIFont::Strong, EUITone::Muted);
    const FString Name = NewProjectName.IsEmpty() ? FString("MyGame") : NewProjectName;
    const FString Tree = FString::Format(
        "{0}/\n"
        "\xE2\x94\x9C\xE2\x94\x80 {0}.project\n"
        "\xE2\x94\x9C\xE2\x94\x80 CMakeLists.txt\n"
        "\xE2\x94\x9C\xE2\x94\x80 CMakePresets.json\n"
        "\xE2\x94\x9C\xE2\x94\x80 Content/\n"
        "\xE2\x94\x94\xE2\x94\x80 Source/{0}/\n"
        "   \xE2\x94\x9C\xE2\x94\x80 CMakeLists.txt\n"
        "   \xE2\x94\x94\xE2\x94\x80 Private/{0}Game.cpp   class M{0}Game",
        Name);
    const float TreeHeight = FUI::GetLineHeight(EUIFont::Mono) * 8.0f + FUI::Scaled(16.0f);
    FUI::BeginPanel("Tree", {0.0f, TreeHeight}, EUISurface::Field);
    FUI::TextMono(Tree, EUITone::Normal);
    FUI::EndPanel();
    FUI::Space(4.0f);
    FUI::CommandLine(GetCreateCommand());
    FUI::EndPanel();
}

void MLauncher::DrawTemplatesView()
{
    FUI::Space(4.0f);
    FUI::Title("Templates");
    FUI::TextWrapped("A new project starts as a copy of a template folder in Engine/Templates. To make your own, copy Blank and edit its Template.toml; it shows up here at once.", EUITone::Muted);
    FUI::Space(6.0f);

    // Cards at least 260 px wide fill the width
    const float Gap = FUI::Scaled(10.0f);
    const float Available = FUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (FUI::Scaled(260.0f) + Gap)));
    const float CardWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    for (int32 Index = 0; Index < Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            FUI::SameLine(10.0f);
        }
        if (DrawTemplateDetails(Templates[Index], CardWidth))
        {
            SelectedTemplate = Index;
            SetView(EView::NewProject);
        }
    }
    FUI::Space(6.0f);

    // How a template becomes a project
    const FStringView Rules = "While copying, __ProjectName__ in file and folder names becomes the project name, and the ProjectName, ProjectId and EngineDirectory placeholders inside files are filled in.";
    const float RulesHeight = FUI::MeasureTextHeight(Rules, Available - FUI::Scaled(24.0f)) + FUI::Scaled(20.0f);
    FUI::BeginPanel("Rules", {Available, RulesHeight}, EUISurface::Panel);
    FUI::TextWrapped(Rules, EUITone::Muted);
    FUI::EndPanel();
}

bool MLauncher::DrawTemplateDetails(const FProjectTemplate& Template, float Width)
{
    // A card with a larger picture, the folder, and a button that starts a project from it
    const float Padding = FUI::GetStyle().Metrics.WindowPadding.X;
    const float TextWidth = Width - FUI::Scaled(Padding) * 2.0f;
    const FString Folder = ShortenPath(Template.Directory);
    const float Height = FUI::Scaled(Padding * 2.0f + 84.0f) + FUI::GetItemSpacing().Y * 5.0f + FUI::GetLineHeight(EUIFont::Strong)
        + FUI::MeasureTextHeight(Template.Description, TextWidth) + FUI::GetLineHeight(EUIFont::MonoSmall) + FUI::GetFieldHeight();

    FUI::BeginPanel(FString::Format("Template.{}", Template.Name), {Width, Height}, EUISurface::Panel);
    DrawTemplatePicture(84.0f);
    FUI::Heading(Template.Name);
    FUI::TextWrapped(Template.Description, EUITone::Muted);
    FUI::TextInFont(Folder, EUIFont::MonoSmall, EUITone::Faint);
    FUI::Tooltip(Template.Directory);
    const bool bUse = FUI::Button("Use this template");
    FUI::EndPanel();
    return bUse;
}

void MLauncher::DrawTemplatePicture(float Height)
{
    // A little ground and a hero on it, on the picture background
    const FUIColors& Colors = FUI::GetStyle().Colors;
    const FUICanvas Canvas("Picture", {FUI::GetAvailableSize().X, FUI::Scaled(Height)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Picture, FUI::Scaled(3.0f));
    const float Ground = FUI::Scaled(14.0f);
    Canvas.FillRect({0.0f, Size.Y - Ground}, Size, FColor::FromHex(0x323946));
    const float Hero = FUI::Scaled(14.0f);
    const float HeroLeft = Size.X * 0.44f;
    Canvas.FillRect({HeroLeft, Size.Y - Ground - Hero}, {HeroLeft + Hero, Size.Y - Ground}, FColor::FromHex(0x6FA8FF), FUI::Scaled(2.0f));
}

void MLauncher::SetView(EView NewView)
{
    // Template folders may have changed since the last look
    if (NewView != View && (NewView == EView::NewProject || NewView == EView::Templates))
    {
        RefreshTemplates();
    }
    View = NewView;
}

void MLauncher::RefreshTemplates()
{
    const TResult<TArray<FProjectTemplate>> Found = FProjectTemplate::FindAll(FPath::Combine(EngineDirectory, "Templates"));
    if (Found.IsError())
    {
        ShowError(Found.GetError().Message);
        return;
    }
    Templates = Found.GetValue();
    SelectedTemplate = FMath::Clamp(SelectedTemplate, 0, FMath::Max(Templates.Num() - 1, 0));
}

bool MLauncher::DrawTemplateGrid()
{
    // Cards at least 200 px wide fill the width
    const float Gap = FUI::Scaled(10.0f);
    const float Available = FUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (FUI::Scaled(200.0f) + Gap)));
    const float CardWidth = FMath::Min((Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns), FUI::Scaled(320.0f));
    bool bClicked = false;
    for (int32 Index = 0; Index < Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            FUI::SameLine(10.0f);
        }
        if (DrawTemplateCard(Templates[Index], Index == SelectedTemplate, CardWidth))
        {
            SelectedTemplate = Index;
            bClicked = true;
        }
        FUI::Tooltip("Start a new project from this template.");
    }
    return bClicked;
}

bool MLauncher::DrawTemplateCard(const FProjectTemplate& Template, bool bSelected, float Width)
{
    const FUIColors& Colors = FUI::GetStyle().Colors;
    const float Padding = FUI::Scaled(8.0f);
    const float PictureHeight = FUI::Scaled(64.0f);
    const float TextWidth = Width - Padding * 2.0f;
    const float DescriptionHeight = FUI::MeasureTextHeight(Template.Description, TextWidth);
    const float Height = Padding * 2.0f + PictureHeight + FUI::Scaled(6.0f) + FUI::GetLineHeight(EUIFont::Strong) + FUI::Scaled(4.0f) + DescriptionHeight;

    const FUICanvas Canvas(FString::Format("Template.{}", Template.Name), {Width, Height});
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = FUI::Scaled(5.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Canvas.IsHovered() ? Colors.Raised : Colors.Panel, Rounding);
    Canvas.StrokeRect(FVector2::Zero(), Size, bSelected ? Colors.Accent : Colors.LineSoft, bSelected ? FUI::Scaled(1.5f) : 1.0f, Rounding);

    // The picture: a little ground and a hero on it
    const FVector2 PictureMin{Padding, Padding};
    const FVector2 PictureMax{Size.X - Padding, Padding + PictureHeight};
    Canvas.FillRect(PictureMin, PictureMax, Colors.Picture, FUI::Scaled(3.0f));
    const float Ground = FUI::Scaled(14.0f);
    Canvas.FillRect({PictureMin.X, PictureMax.Y - Ground}, PictureMax, FColor::FromHex(0x323946));
    const float Hero = FUI::Scaled(14.0f);
    const float HeroLeft = PictureMin.X + (PictureMax.X - PictureMin.X) * 0.44f;
    Canvas.FillRect({HeroLeft, PictureMax.Y - Ground - Hero}, {HeroLeft + Hero, PictureMax.Y - Ground}, FColor::FromHex(0x6FA8FF), FUI::Scaled(2.0f));

    const float NameTop = PictureMax.Y + FUI::Scaled(6.0f);
    {
        const FUIFontScope Strong(EUIFont::Strong);
        Canvas.Text({Padding, NameTop}, Template.Name, Colors.Text);
    }
    Canvas.TextWrapped({Padding, NameTop + FUI::GetLineHeight(EUIFont::Strong) + FUI::Scaled(4.0f)}, TextWidth, Template.Description, Colors.TextMuted);
    return Canvas.WasClicked();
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
    OutputNote.Clear();
    RefreshLogLines();

    Settings.AddRecentProject(ProjectFile, GetUnixSeconds());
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

    Settings.AddRecentProject(ProjectFile.GetValue(), GetUnixSeconds());
    Settings.LastNewProjectFolder = Folder;
    SaveSettings();
    RefreshProjects();
    SelectedProject = 0;

    // Output says what happened, in place of the last build's log
    OpenTask.Reset();
    LogLines.Clear();
    LogLength = 0;
    OutputNote = FString::Format("Created {} in {}. Press Build & Run to play it.", NewProjectName, ShortenPath(FPath::GetDirectory(ProjectFile.GetValue())));
    NewProjectName = "MyGame";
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
            Settings.AddRecentProject(ProjectFile, 0);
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
        Project.OpenedAt = Settings.OpenedTimes.FindRef(File);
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
        // A located project takes the place of the missing one in the list, without building it
        if (!LocatingProjectFile.IsEmpty())
        {
            const int64 OpenedAt = Settings.OpenedTimes.FindRef(LocatingProjectFile);
            Settings.RemoveRecentProject(LocatingProjectFile);
            Settings.AddRecentProject(File.GetValue(), OpenedAt);
            LocatingProjectFile.Clear();
            SaveSettings();
            RefreshProjects();
            SelectedProject = 0;
        }
        else
        {
            OpenProject(File.GetValue());
        }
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
        return {"Building\xE2\x80\xA6", EUITone::Accent};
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

void MLauncher::LocateSelectedProject(MApplication& Application)
{
    const FProjectEntry* const Project = GetSelectedProject();
    if (Project == nullptr)
    {
        return;
    }
    LocatingProjectFile = Project->File;
    OpenProjectDialog.OpenFile(Application, "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder());
}

TResult<void> MLauncher::ValidateNewProject() const
{
    if (NewProjectName.IsEmpty())
    {
        return MakeError("Enter a name.");
    }
    if (const TResult<void> NameCheck = FProjectDescriptor::ValidateName(NewProjectName); NameCheck.IsError())
    {
        return NameCheck;
    }
    for (const FProjectEntry& Project : Projects)
    {
        if (Project.Name.ToLower() == NewProjectName.ToLower())
        {
            return MakeError("You already have a project called {}.", Project.Name);
        }
    }
    if (FFileSystem::IsDirectory(FPath::Combine(NewProjectFolder, NewProjectName)))
    {
        return MakeError("There is already a folder named {} in that folder.", NewProjectName);
    }
    return {};
}

float MLauncher::GetBuildProgress() const
{
    // The newest "[step/steps]" line of the build tool tells how far it got
    for (int32 Index = LogLines.Num() - 1; Index >= 0; --Index)
    {
        const FStringView Line = LogLines[Index];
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

FString MLauncher::FormatOpenedTime(int64 OpenedAt)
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

int64 MLauncher::GetUnixSeconds()
{
    return static_cast<int64>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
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
    return FString::Format("{} -NewProject={} -Location={} -Template={}", Launcher, Name, FPath::Normalize(NewProjectFolder), Template);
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
