#include "UI/Library/FUIStyles.h"
#include "ProjectBrowser/UI/SProjectBrowser.h"

#include "Application/MApplication.h"
#include "ProjectBrowser/Library/FProjectBrowser.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

void SProjectBrowser::Draw(FProjectBrowserData& Data, MApplication& Application)
{
    for (const FBrowserNotice& Notice : FProjectBrowser::TakeNotices(Data))
    {
        SUI::Notify(Notice.Kind, Notice.Text);
    }

    SUI::BeginFullWindow("Launcher");
    const bool bCompact = SUI::GetAvailableSize().X < SUI::Scaled(CompactSidebarBelowWidth);
    const FVector2 Available = SUI::GetAvailableSize();

    SUI::BeginPanel("Sidebar", {SUI::Scaled(bCompact ? CompactSidebarWidth : SidebarWidth), Available.Y}, EUISurface::Chrome, false);
    DrawSidebar(Data, bCompact);
    SUI::EndPanel();

    SUI::SameLine(0.0f);
    SUI::BeginPanel("Main", {0.0f, Available.Y}, EUISurface::Base, false);
    switch (Data.View)
    {
    case EBrowserView::Projects:   DrawProjectsView(Data, Application); break;
    case EBrowserView::NewProject: DrawNewProjectView(Data, Application); break;
    case EBrowserView::Templates:  DrawTemplatesView(Data); break;
    }
    SUI::EndPanel();
    SUI::EndFullWindow();
}

void SProjectBrowser::DrawSidebar(FProjectBrowserData& Data, bool bCompact)
{
    // The brand: the moon, the name and the engine's version and build
    SUI::Space(4.0f);
    if (bCompact)
    {
        SUI::Icon(EUIIcon::Moon, EUITone::Accent);
    }
    else
    {
        SUI::Indent(6.0f);
        SUI::TextInFont(SUI::IconText(EUIIcon::Moon), EUIFont::Title, EUITone::Accent);
        SUI::SameLine(10.0f);
        SUI::BeginGroup();
        SUI::Heading("Moon");
        SUI::TextInFont(FString::Format("Engine {} \xC2\xB7 {}", ENGINE_VERSION_TEXT, FProjectBrowser::GetBuildName()), EUIFont::Small, EUITone::Faint);
        SUI::EndGroup();
        SUI::Unindent(6.0f);
    }
    SUI::Space(12.0f);

    struct FNavEntry
    {
        EUIIcon Icon;
        FStringView Label;
        EBrowserView Target;
    };
    static constexpr FNavEntry Entries[] = {
        {EUIIcon::Folder, "Projects", EBrowserView::Projects},
        {EUIIcon::NewProject, "New Project", EBrowserView::NewProject},
        {EUIIcon::Template, "Templates", EBrowserView::Templates},
    };
    for (const FNavEntry& Entry : Entries)
    {
        const bool bSelected = Data.View == Entry.Target;
        if (bCompact ? SUI::IconButton(Entry.Icon, Entry.Label, bSelected ? EUIButton::Secondary : EUIButton::Ghost) : SUI::NavItem(Entry.Icon, Entry.Label, bSelected))
        {
            FProjectBrowser::SetView(Data, Entry.Target);
        }
    }
    const bool bOpenDocs = bCompact ? SUI::IconButton(EUIIcon::Documentation, "Documentation") : SUI::NavItem(EUIIcon::Documentation, "Documentation", false);
    if (!bCompact)
    {
        SUI::Tooltip("Opens the engine documentation in your Markdown viewer.");
    }
    if (bOpenDocs)
    {
        FProjectBrowser::OpenDocumentation(Data);
    }

    if (!bCompact)
    {
        DrawToolchain(Data);
    }
}

void SProjectBrowser::DrawToolchain(const FProjectBrowserData& Data)
{
    // The card sits at the bottom of the sidebar
    const TArray<FToolchainLine> Lines = FProjectBrowser::GetToolchain();
    const float LineHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::GetItemSpacing().Y;
    const float CardHeight = SUI::Scaled(16.0f) + SUI::GetLineHeight(EUIFont::Section) + LineHeight * static_cast<float>(Lines.Num()) + SUI::GetLineHeight(EUIFont::MonoSmall) + SUI::Scaled(14.0f);
    SUI::Space(FMath::Max(0.0f, SUI::GetAvailableSize().Y - CardHeight - SUI::GetItemSpacing().Y * 2.0f) / SUI::Scaled(1.0f));

    SUI::BeginPanel("Toolchain", {0.0f, CardHeight}, EUISurface::Chrome);
    SUI::SectionLabel("Toolchain");
    for (const FToolchainLine& Line : Lines)
    {
        SUI::Icon(Line.bGood ? EUIIcon::Check : EUIIcon::Warning, Line.bGood ? EUITone::Ok : EUITone::Warning);
        SUI::SameLine(6.0f);
        SUI::Text(Line.Text);
    }
    SUI::Separator();
    SUI::TextInFont(FProjectBrowser::ShortenPath(Data, Data.EngineDirectory), EUIFont::MonoSmall, EUITone::Faint);
    SUI::Tooltip(Data.EngineDirectory);
    SUI::EndPanel();
}

void SProjectBrowser::DrawProjectsView(FProjectBrowserData& Data, MApplication& Application)
{
    // One row: the title and the count, then the search and the actions on the right
    static constexpr FStringView OpenOtherLabel = "Open Other\xE2\x80\xA6";
    SUI::Space(4.0f);
    SUI::Title("Projects");
    SUI::SameLine(10.0f);
    SUI::AlignToFields();
    SUI::Text(FString::Format("{}", Data.Projects.Num()), EUITone::Faint);

    const float Spacing = SUI::GetItemSpacing().X;
    const float ActionsWidth = SUI::Scaled(SearchWidth) + SUI::GetButtonWidth(OpenOtherLabel) + SUI::GetButtonWidth("New Project", EUIIcon::Plus) + Spacing * 2.0f;
    SUI::SameLine();
    if (SUI::GetAvailableSize().X < ActionsWidth)
    {
        // A narrow window puts the search and the actions on their own row
        SUI::Space(0.0f);
    }
    SUI::AlignRight(ActionsWidth);
    SUI::SetNextWidth(SUI::Scaled(SearchWidth));
    FString Search = Data.Search;
    if (SUI::SearchBox("ProjectSearch", Search, "Search projects"))
    {
        FProjectBrowser::SetSearch(Data, Search);
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsChoosingProject(Data) || FProjectBrowser::IsBuilding(Data));
        if (SUI::Button(OpenOtherLabel))
        {
            FProjectBrowser::OpenOther(Data, Application);
        }
    }
    SUI::SameLine();
    if (SUI::Button("New Project", EUIButton::Primary, EUIIcon::Plus))
    {
        FProjectBrowser::SetView(Data, EBrowserView::NewProject);
    }
    SUI::Space(6.0f);

    // Each panel is followed by the item spacing, so the heights leave room for it
    const FVector2 Available = SUI::GetAvailableSize();
    const float Gap = SUI::GetItemSpacing().Y;
    const float OutputPixels = FMath::Min(SUI::Scaled(OutputHeight), Available.Y * 0.4f);
    const float TopHeight = Available.Y - OutputPixels - Gap * 2.0f;
    const bool bStacked = Available.X < SUI::Scaled(StackedDetailsBelowWidth);

    if (bStacked)
    {
        DrawProjectList(Data, {Available.X, (TopHeight - Gap) * 0.45f});
        DrawProjectDetails(Data, Application, {Available.X, (TopHeight - Gap) * 0.55f});
    }
    else
    {
        const float DetailsPixels = SUI::Scaled(DetailsWidth);
        DrawProjectList(Data, {Available.X - DetailsPixels - SUI::Scaled(8.0f), TopHeight});
        SUI::SameLine(8.0f);
        DrawProjectDetails(Data, Application, {DetailsPixels, TopHeight});
    }
    DrawOutput(Data, {Available.X, OutputPixels});
}

void SProjectBrowser::DrawProjectList(FProjectBrowserData& Data, FVector2 Size)
{
    SUI::BeginPanel("ProjectList", Size, EUISurface::Panel);
    if (Data.Projects.IsEmpty())
    {
        SUI::Space(8.0f);
        SUI::TextWrapped("No projects yet. Create one with New Project, or open an existing .project file with Open Other\xE2\x80\xA6", EUITone::Muted);
        SUI::EndPanel();
        return;
    }

    // Rows only: a picture with initials, the name above the folder, and the status above when it was opened
    static constexpr FUIColumn Columns[] = {{"Project", 0.0f, 1.0f}, {"Status", 150.0f, 0.0f}};
    if (SUI::BeginTable("Projects", Columns, 0.0f, false))
    {
        int32 Shown = 0;
        for (int32 Index = 0; Index < Data.Projects.Num(); ++Index)
        {
            const FProjectEntry& Project = Data.Projects[Index];
            if (!FProjectBrowser::IsShown(Data, Project))
            {
                continue;
            }
            ++Shown;

            // A tall row; the picture, the name over the folder, and the status over the time each sit in its middle
            SUI::TableRow(40.0f);
            SUI::TableColumn();
            if (SUI::SelectableRow(Project.File, Index == Data.SelectedProject))
            {
                FProjectBrowser::SelectProject(Data, Index);
            }
            if (SUI::WasDoubleClicked() && Project.bExists && !FProjectBrowser::IsBuilding(Data))
            {
                FProjectBrowser::OpenProject(Data, Project.File);
            }

            SUI::AlignMiddle(SUI::Scaled(30.0f));
            SUI::InitialsTile(FProjectBrowser::GetInitials(Project.Name), FProjectBrowser::GetTileColor(Project.Name), 30.0f);
            SUI::SameLine(10.0f);
            SUI::BeginMiddle("Name");
            SUI::Heading(Project.Name);
            SUI::TextInFont(FProjectBrowser::ShortenPath(Data, Project.Directory), EUIFont::MonoSmall, EUITone::Faint);
            SUI::EndMiddle("Name");
            SUI::Tooltip(Project.File);

            SUI::TableColumn();
            const FProjectStatus Status = FProjectBrowser::GetStatus(Data, Project);
            SUI::BeginMiddle("Status");
            SUI::AlignRight(SUI::MeasureText(Status.Text, EUIFont::Section) + SUI::Scaled(14.0f));
            SUI::Badge(Status.Text, Status.Tone);
            const FString Opened = FProjectBrowser::FormatOpenedTime(Project.OpenedAt);
            SUI::AlignRight(SUI::MeasureText(Opened, EUIFont::Small));
            SUI::TextInFont(Opened, EUIFont::Small, EUITone::Faint);
            SUI::EndMiddle("Status");
        }
        SUI::EndTable();
        if (Shown == 0)
        {
            SUI::Space(16.0f);
            SUI::Text(FString::Format("No project matches \xE2\x80\x9C{}\xE2\x80\x9D.", Data.Search), EUITone::Faint);
        }
    }
    SUI::EndPanel();
}

void SProjectBrowser::DrawProjectDetails(FProjectBrowserData& Data, MApplication& Application, FVector2 Size)
{
    SUI::BeginPanel("Details", Size, EUISurface::Panel);
    const FProjectEntry* const Project = FProjectBrowser::GetSelectedProject(Data);
    if (Project == nullptr)
    {
        SUI::Space(8.0f);
        SUI::TextWrapped("Select a project to see its details.", EUITone::Faint);
        SUI::EndPanel();
        return;
    }

    DrawProjectPicture(*Project);
    SUI::Heading(Project->Name);
    SUI::TextWrapped(Project->Description.IsEmpty() ? FStringView("No description.") : FStringView(Project->Description), EUITone::Muted);
    SUI::Space(2.0f);

    if (SUI::BeginProperties("ProjectProperties"))
    {
        const FStringView Dash = "\xE2\x80\x94";
        SUI::Property("Id");
        SUI::TextInFont(Project->Id.IsEmpty() ? Dash : FStringView(Project->Id), EUIFont::MonoSmall);
        SUI::Property("Version");
        SUI::Text(Project->Version.IsEmpty() ? Dash : FStringView(Project->Version));
        SUI::Property("Startup scene");
        SUI::Text(Project->bHasStartupScene ? "Yes" : "None", Project->bHasStartupScene ? EUITone::Normal : EUITone::Faint);
        SUI::Property("Folder");
        SUI::TextMono(FProjectBrowser::ShortenPath(Data, Project->Directory));
        SUI::Tooltip(Project->Directory);
        SUI::EndProperties();
    }

    // The configuration takes the whole width, without a label
    int32 Configuration = FProjectBrowser::GetConfiguration(Data);
    static constexpr FStringView ConfigurationTips[] = {
        "Sanitizers on: slow, but catches memory bugs.",
        "Optimized, with checks and debug UI.",
        "What players get: no debug UI and no checks.",
    };
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsBuilding(Data));
        if (SUI::Segmented("Configuration", FProjectBrowser::Configurations, Configuration, ConfigurationTips, SUI::GetAvailableSize().X))
        {
            FProjectBrowser::SetConfiguration(Data, Configuration);
        }
    }

    // Build & Run, or Locate Folder when the project is gone; then the editor and the other actions
    if (!Project->bExists)
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsChoosingProject(Data));
        if (SUI::WideButton("Locate Folder\xE2\x80\xA6"))
        {
            FProjectBrowser::LocateSelectedProject(Data, Application);
        }
        SUI::Tooltip("The project file was moved or deleted. Find its .project file, and the list follows it.");
    }
    else
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsBuilding(Data));
        if (SUI::WideButton(FProjectBrowser::IsBuilding(Data) ? "Building\xE2\x80\xA6" : "Build & Run", EUIButton::Primary, EUIIcon::Play))
        {
            FProjectBrowser::OpenProject(Data, Project->File);
        }
    }
    const float MoreWidth = SUI::GetFieldHeight() + SUI::GetItemSpacing().X;
    {
        const SUIDisabledScope Disabled(!Project->bExists || FProjectBrowser::IsBuilding(Data));
        if (SUI::WideButton("Open in Editor", EUIButton::Secondary, EUIIcon::None, MoreWidth))
        {
            FProjectBrowser::OpenProject(Data, Project->File, EBuildTarget::Editor);
        }
    }
    SUI::Tooltip("Builds the project and opens its editor. Shipping builds have no editor, so a Development build opens.");
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::More, "More actions", EUIButton::Secondary))
    {
        SUI::OpenPopupMenu("ProjectActions");
    }
    if (SUI::BeginPopupMenu("ProjectActions"))
    {
        if (SUI::MenuItem("Show in Folder", "", false, Project->bExists))
        {
            FProjectBrowser::ShowSelectedInFolder(Data);
        }
        if (SUI::MenuItem("Remove from List", "", false, !FProjectBrowser::IsBuilding(Data)))
        {
            SUI::OpenConfirm("RemoveProject");
        }
        SUI::EndPopupMenu();
    }
    if (SUI::ConfirmDialog("RemoveProject", FString::Format("Remove {} from the list?", Project->Name),
            "The launcher forgets the project. Its files stay where they are, and Open Other\xE2\x80\xA6 brings it back.", "Remove", EUIButton::Danger)
        == EUIConfirm::Confirmed)
    {
        FProjectBrowser::RemoveSelectedProject(Data);
        SUI::EndPanel();
        return;
    }

    if (Project->bExists)
    {
        SUI::Space(4.0f);
        SUI::CommandLine(FProjectBrowser::GetBuildCommand(Data, *Project));
    }
    SUI::EndPanel();
}

void SProjectBrowser::DrawProjectPicture(const FProjectEntry& Project)
{
    // A picture area with a faint grid: the project's color in the middle, and a note
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("Picture", {SUI::GetAvailableSize().X, SUI::Scaled(100.0f)});
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = SUI::Scaled(4.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Picture, Rounding);
    const FColor GridColor = Colors.Accent.WithAlpha(18);
    const float Cell = SUI::Scaled(24.0f);
    for (float X = Cell; X < Size.X; X += Cell)
    {
        Canvas.Line({X, 0.0f}, {X, Size.Y}, GridColor);
    }
    for (float Y = Cell; Y < Size.Y; Y += Cell)
    {
        Canvas.Line({0.0f, Y}, {Size.X, Y}, GridColor);
    }
    Canvas.StrokeRect(FVector2::Zero(), Size, Colors.LineSoft, 1.0f, Rounding);

    const float Square = SUI::Scaled(22.0f);
    const FVector2 SquareMin{Size.X * 0.46f, Size.Y * 0.52f - Square * 0.5f};
    Canvas.FillRect(SquareMin, SquareMin + FVector2{Square, Square}, Project.bExists ? Colors.Accent : Colors.ControlLine, SUI::Scaled(3.0f));

    const SUIFontScope Small(EUIFont::Small);
    const FStringView Note = Project.bExists ? FStringView("No screenshot yet \xC2\xB7 game thumbnails come later") : FStringView("The folder was moved or deleted");
    Canvas.Text({SUI::Scaled(8.0f), Size.Y - SUI::GetLineHeight(EUIFont::Small) - SUI::Scaled(6.0f)}, Note, Colors.TextFaint);
}

void SProjectBrowser::DrawOutput(FProjectBrowserData& Data, FVector2 Size)
{
    SUI::BeginPanel("Output", Size, EUISurface::Field);

    // The header: the name, the state in its color, the progress, and Cancel while a build runs
    const FOutputView Output = FProjectBrowser::GetOutput(Data);
    SUI::TextInFont("Output", EUIFont::Strong);
    SUI::SameLine(10.0f);
    SUI::Text(Output.State, Output.StateTone);
    SUI::SameLine(10.0f);
    const float CancelWidth = Output.bCanCancel ? SUI::GetButtonWidth("Cancel Build") + SUI::GetItemSpacing().X : 0.0f;
    {
        const SUICanvas Track("Progress", {FMath::Min(SUI::Scaled(260.0f), FMath::Max(SUI::GetAvailableSize().X - CancelWidth, 1.0f)), SUI::GetLineHeight(EUIFont::Text)});
        const FVector2 TrackSize = Track.GetSize();
        const float Top = (TrackSize.Y - SUI::Scaled(4.0f)) * 0.5f;
        Track.FillRect({0.0f, Top}, {TrackSize.X, Top + SUI::Scaled(4.0f)}, SUI::GetStyle().Colors.LineSoft, SUI::Scaled(2.0f));
        if (Output.Progress > 0.0f)
        {
            Track.FillRect({0.0f, Top}, {TrackSize.X * FMath::Clamp(Output.Progress, 0.0f, 1.0f), Top + SUI::Scaled(4.0f)}, FUIStyles::GetToneColor(SUI::GetStyle(), Output.BarTone), SUI::Scaled(2.0f));
        }
    }
    if (Output.bCanCancel)
    {
        SUI::SameLine();
        SUI::AlignRight(SUI::GetButtonWidth("Cancel Build"));
        if (SUI::Button("Cancel Build"))
        {
            FProjectBrowser::CancelBuild(Data);
        }
    }
    SUI::Separator();

    SUI::BeginLog("BuildLog", {0.0f, 0.0f}, EUILog::Plain);
    for (const FOutputLine& Line : Output.Lines)
    {
        SUI::LogLine(Line.Text, Line.Tone);
    }
    SUI::EndLog(true);
    SUI::EndPanel();
}

void SProjectBrowser::DrawNewProjectView(FProjectBrowserData& Data, MApplication& Application)
{
    SUI::Space(4.0f);
    if (SUI::Button("\xE2\x80\xB9"))
    {
        FProjectBrowser::SetView(Data, EBrowserView::Projects);
    }
    SUI::Tooltip("Back to projects");
    SUI::SameLine(10.0f);
    SUI::Title("New Project");
    SUI::Space(6.0f);

    if (Data.Templates.IsEmpty())
    {
        SUI::Message(EUITone::Error, FString::Format("No templates found in \xE2\x80\x9C{}/Templates\xE2\x80\x9D.", Data.EngineDirectory));
        return;
    }

    SUI::TextInFont("Template", EUIFont::Strong, EUITone::Muted);
    DrawTemplateGrid(Data);
    SUI::Space(8.0f);

    // The form on the left, what it makes on the right; one above the other in a narrow window
    const FVector2 Available = SUI::GetAvailableSize();
    const bool bStacked = Available.X < SUI::Scaled(StackedDetailsBelowWidth);
    const float FormWidth = bStacked ? Available.X : Available.X * 0.55f;
    const TResult<void> Check = FProjectBrowser::ValidateNewProject(Data);

    SUI::BeginPanel("Form", {FormWidth, bStacked ? Available.Y * 0.55f : Available.Y}, EUISurface::Base, false);
    SUI::TextInFont("Name", EUIFont::Strong, EUITone::Muted);
    FString Name = Data.NewProjectName;
    if (SUI::TextField("Name", Name, "MyGame", EUIFont::Text, Check.IsError() ? EUITone::Error : EUITone::Normal))
    {
        FProjectBrowser::SetNewProjectName(Data, Name);
    }
    if (Check.IsError())
    {
        SUI::Icon(EUIIcon::Error, EUITone::Error);
        SUI::SameLine(6.0f);
        SUI::TextInFont(Check.GetError().Message, EUIFont::Small, EUITone::Error);
    }
    else
    {
        SUI::Icon(EUIIcon::Check, EUITone::Ok);
        SUI::SameLine(6.0f);
        SUI::TextInFont(FString::Format("Becomes the folder, module, executable and the class M{}Game.", Data.NewProjectName), EUIFont::Small, EUITone::Ok);
    }
    SUI::Space(4.0f);

    SUI::TextInFont("Folder", EUIFont::Strong, EUITone::Muted);
    static constexpr FStringView BrowseLabel = "Browse\xE2\x80\xA6";
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetButtonWidth(BrowseLabel) - SUI::GetItemSpacing().X);
    FString Folder = Data.NewProjectFolder;
    if (SUI::TextField("Folder", Folder, "", EUIFont::Mono))
    {
        FProjectBrowser::SetNewProjectFolder(Data, Folder);
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsChoosingFolder(Data));
        if (SUI::Button(BrowseLabel))
        {
            FProjectBrowser::BrowseNewProjectFolder(Data, Application);
        }
    }
    SUI::Space(4.0f);

    SUI::TextInFont("Description", EUIFont::Strong, EUITone::Muted);
    SUI::SameLine(4.0f);
    SUI::Text("(optional)", EUITone::Faint);
    FString Description = Data.NewProjectDescription;
    if (SUI::TextField("Description", Description, "One line about the game"))
    {
        FProjectBrowser::SetNewProjectDescription(Data, Description);
    }
    SUI::Space(8.0f);
    {
        const SUIDisabledScope Disabled(Check.IsError() || Data.NewProjectFolder.IsEmpty());
        if (SUI::Button("Create Project", EUIButton::Primary))
        {
            FProjectBrowser::CreateProject(Data);
        }
    }
    SUI::SameLine();
    if (SUI::Button("Cancel"))
    {
        FProjectBrowser::SetView(Data, EBrowserView::Projects);
    }
    SUI::EndPanel();

    if (!bStacked)
    {
        SUI::SameLine(16.0f);
    }
    SUI::BeginPanel("Preview", {0.0f, 0.0f}, EUISurface::Base, false);
    SUI::TextInFont("Will create", EUIFont::Strong, EUITone::Muted);
    const FString Tree = FProjectBrowser::GetNewProjectTree(Data);
    const float TreeHeight = SUI::GetLineHeight(EUIFont::Mono) * 8.0f + SUI::Scaled(16.0f);
    SUI::BeginPanel("Tree", {0.0f, TreeHeight}, EUISurface::Field);
    SUI::TextMono(Tree, EUITone::Normal);
    SUI::EndPanel();
    SUI::Space(4.0f);
    SUI::CommandLine(FProjectBrowser::GetCreateCommand(Data));
    SUI::EndPanel();
}

void SProjectBrowser::DrawTemplatesView(FProjectBrowserData& Data)
{
    SUI::Space(4.0f);
    SUI::Title("Templates");
    SUI::TextWrapped("A new project starts as a copy of a template folder in Engine/Templates. To make your own, copy Blank and edit its Template.toml; it shows up here at once.", EUITone::Muted);
    SUI::Space(6.0f);

    // Cards at least 260 px wide fill the width
    const float Gap = SUI::Scaled(10.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(260.0f) + Gap)));
    const float CardWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    for (int32 Index = 0; Index < Data.Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(10.0f);
        }
        if (DrawTemplateDetails(Data, Data.Templates[Index], CardWidth))
        {
            FProjectBrowser::SelectTemplate(Data, Index);
            FProjectBrowser::SetView(Data, EBrowserView::NewProject);
        }
    }
    SUI::Space(6.0f);

    // How a template becomes a project
    const FStringView Rules = "While copying, __ProjectName__ in file and folder names becomes the project name, and the ProjectName, ProjectId and EngineDirectory placeholders inside files are filled in.";
    const float RulesHeight = SUI::MeasureTextHeight(Rules, Available - SUI::Scaled(24.0f)) + SUI::Scaled(20.0f);
    SUI::BeginPanel("Rules", {Available, RulesHeight}, EUISurface::Panel);
    SUI::TextWrapped(Rules, EUITone::Muted);
    SUI::EndPanel();
}

bool SProjectBrowser::DrawTemplateDetails(const FProjectBrowserData& Data, const FProjectTemplate& Template, float Width)
{
    // A card with a larger picture, the folder, and a button that starts a project from it
    const float Padding = SUI::GetStyle().Metrics.WindowPadding.X;
    const float TextWidth = Width - SUI::Scaled(Padding) * 2.0f;
    const FString Folder = FProjectBrowser::ShortenPath(Data, Template.Directory);
    const float Height = SUI::Scaled(Padding * 2.0f + 84.0f) + SUI::GetItemSpacing().Y * 5.0f + SUI::GetLineHeight(EUIFont::Strong)
        + SUI::MeasureTextHeight(Template.Description, TextWidth) + SUI::GetLineHeight(EUIFont::MonoSmall) + SUI::GetFieldHeight();

    SUI::BeginPanel(FString::Format("Template.{}", Template.Name), {Width, Height}, EUISurface::Panel);
    DrawTemplatePicture(84.0f);
    SUI::Heading(Template.Name);
    SUI::TextWrapped(Template.Description, EUITone::Muted);
    SUI::TextInFont(Folder, EUIFont::MonoSmall, EUITone::Faint);
    SUI::Tooltip(Template.Directory);
    const bool bUse = SUI::Button("Use This Template");
    SUI::EndPanel();
    return bUse;
}

void SProjectBrowser::DrawTemplatePicture(float Height)
{
    // A little ground and a hero on it, on the picture background
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("Picture", {SUI::GetAvailableSize().X, SUI::Scaled(Height)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Picture, SUI::Scaled(3.0f));
    const float Ground = SUI::Scaled(14.0f);
    Canvas.FillRect({0.0f, Size.Y - Ground}, Size, FColor::FromHex(0x323946));
    const float Hero = SUI::Scaled(14.0f);
    const float HeroLeft = Size.X * 0.44f;
    Canvas.FillRect({HeroLeft, Size.Y - Ground - Hero}, {HeroLeft + Hero, Size.Y - Ground}, FColor::FromHex(0x6FA8FF), SUI::Scaled(2.0f));
}

void SProjectBrowser::DrawTemplateGrid(FProjectBrowserData& Data)
{
    // Cards at least 200 px wide fill the width
    const float Gap = SUI::Scaled(10.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(200.0f) + Gap)));
    const float CardWidth = FMath::Min((Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns), SUI::Scaled(320.0f));
    for (int32 Index = 0; Index < Data.Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(10.0f);
        }
        if (DrawTemplateCard(Data.Templates[Index], Index == Data.SelectedTemplate, CardWidth))
        {
            FProjectBrowser::SelectTemplate(Data, Index);
        }
        SUI::Tooltip("Start a new project from this template.");
    }
}

bool SProjectBrowser::DrawTemplateCard(const FProjectTemplate& Template, bool bSelected, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Padding = SUI::Scaled(8.0f);
    const float PictureHeight = SUI::Scaled(64.0f);
    const float TextWidth = Width - Padding * 2.0f;
    const float DescriptionHeight = SUI::MeasureTextHeight(Template.Description, TextWidth);
    const float Height = Padding * 2.0f + PictureHeight + SUI::Scaled(6.0f) + SUI::GetLineHeight(EUIFont::Strong) + SUI::Scaled(4.0f) + DescriptionHeight;

    const SUICanvas Canvas(FString::Format("Template.{}", Template.Name), {Width, Height});
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = SUI::Scaled(5.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Canvas.IsHovered() ? Colors.Raised : Colors.Panel, Rounding);
    Canvas.StrokeRect(FVector2::Zero(), Size, bSelected ? Colors.Accent : Colors.LineSoft, bSelected ? SUI::Scaled(1.5f) : 1.0f, Rounding);

    // The picture: a little ground and a hero on it
    const FVector2 PictureMin{Padding, Padding};
    const FVector2 PictureMax{Size.X - Padding, Padding + PictureHeight};
    Canvas.FillRect(PictureMin, PictureMax, Colors.Picture, SUI::Scaled(3.0f));
    const float Ground = SUI::Scaled(14.0f);
    Canvas.FillRect({PictureMin.X, PictureMax.Y - Ground}, PictureMax, FColor::FromHex(0x323946));
    const float Hero = SUI::Scaled(14.0f);
    const float HeroLeft = PictureMin.X + (PictureMax.X - PictureMin.X) * 0.44f;
    Canvas.FillRect({HeroLeft, PictureMax.Y - Ground - Hero}, {HeroLeft + Hero, PictureMax.Y - Ground}, FColor::FromHex(0x6FA8FF), SUI::Scaled(2.0f));

    const float NameTop = PictureMax.Y + SUI::Scaled(6.0f);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text({Padding, NameTop}, Template.Name, Colors.Text);
    }
    Canvas.TextWrapped({Padding, NameTop + SUI::GetLineHeight(EUIFont::Strong) + SUI::Scaled(4.0f)}, TextWidth, Template.Description, Colors.TextMuted);
    return Canvas.WasClicked();
}
