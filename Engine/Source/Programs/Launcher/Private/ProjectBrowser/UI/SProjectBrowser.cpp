#include "ProjectBrowser/UI/SProjectBrowser.h"

#include "Application/MApplication.h"
#include "Misc/Library/FBuild.h"
#include "ProjectBrowser/Library/FProjectBrowser.h"
#include "ProjectBrowser/Library/FProjectBrowserText.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

void SProjectBrowser::Draw(FProjectBrowserData& Data, MApplication& Application)
{
    for (const FBrowserNotice& Notice : FProjectBrowser::TakeNotices(Data))
    {
        SUI::Notify(Notice.Type, Notice.Text);
    }

    SUI::BeginFullWindow("Launcher");
    const bool bCompact = SUI::GetAvailableSize().X < SUI::Scaled(CompactSidebarBelowWidth);
    const FVector2 Available = SUI::GetAvailableSize();

    SUI::BeginPanel("Sidebar", FVector2(SUI::Scaled(bCompact ? CompactSidebarWidth : SidebarWidth), Available.Y),
        EUISurface::Chrome, false);
    DrawSidebar(Data, bCompact);
    SUI::EndPanel();

    SUI::SameLine(0.0f);
    SUI::BeginPanel("Main", FVector2(0.0f, Available.Y), EUISurface::Base, false);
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
        SUI::TextInFont(FString::Format("Engine {} · {}", ENGINE_VERSION_TEXT, FBuild::GetConfigurationName()), EUIFont::Small, EUITone::Faint);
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
        {EUIIcon::FolderPlus, "New Project", EBrowserView::NewProject},
        {EUIIcon::LayoutTemplate, "Templates", EBrowserView::Templates},
    };
    for (const FNavEntry& Entry : Entries)
    {
        const bool bSelected = Data.View == Entry.Target;
        if (bCompact ? SUI::IconButton(Entry.Icon, Entry.Label, bSelected ? EUIButton::Secondary : EUIButton::Ghost) : SUI::NavItem(Entry.Icon, Entry.Label, bSelected))
        {
            FProjectBrowser::SetView(Data, Entry.Target);
        }
    }
    const bool bOpenDocs = bCompact ? SUI::IconButton(EUIIcon::BookOpen, "Documentation") : SUI::NavItem(EUIIcon::BookOpen, "Documentation", false);
    if (!bCompact)
    {
        SUI::Tooltip("Documentation\nOpens the moon website in your browser.");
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

    SUI::BeginPanel("Toolchain", FVector2(0.0f, CardHeight), EUISurface::Chrome);
    SUI::SectionLabel("Toolchain");
    for (const FToolchainLine& Line : Lines)
    {
        SUI::Icon(Line.bGood ? EUIIcon::Check : EUIIcon::TriangleAlert, Line.bGood ? EUITone::Ok : EUITone::Warning);
        SUI::SameLine(6.0f);
        SUI::Text(Line.Text);
    }
    SUI::Separator();
    SUI::TextInFont(FProjectBrowserText::ShortenPath(Data, Data.EngineDirectory), EUIFont::MonoSmall, EUITone::Faint);
    SUI::Tooltip(Data.EngineDirectory);
    SUI::EndPanel();
}

void SProjectBrowser::DrawProjectsView(FProjectBrowserData& Data, MApplication& Application)
{
    // One row: the title and the count, then the search and the actions on the right
    static constexpr FStringView OpenOtherLabel = "Open Project File…";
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
        SUI::Tooltip("Open Project File\nPicks a .project file and opens it in the editor.");
    }
    SUI::SameLine();
    if (SUI::Button("New Project", EUIButton::Primary, EUIIcon::Plus))
    {
        FProjectBrowser::SetView(Data, EBrowserView::NewProject);
    }
    SUI::Tooltip("New Project\nShows the templates to start a new project from.");
    SUI::Space(6.0f);

    // Each panel is followed by the item spacing, so the heights leave room for it
    const FVector2 Available = SUI::GetAvailableSize();
    const float Gap = SUI::GetItemSpacing().Y;
    const float OutputPixels = FMath::Min(SUI::Scaled(OutputHeight), Available.Y * 0.4f);
    const float TopHeight = Available.Y - OutputPixels - Gap * 2.0f;
    const bool bStacked = Available.X < SUI::Scaled(StackedDetailsBelowWidth);

    if (bStacked)
    {
        DrawProjectList(Data, FVector2(Available.X, (TopHeight - Gap) * 0.45f));
        DrawProjectDetails(Data, Application, FVector2(Available.X, (TopHeight - Gap) * 0.55f));
    }
    else
    {
        const float DetailsPixels = SUI::Scaled(DetailsWidth);
        DrawProjectList(Data, FVector2(Available.X - DetailsPixels - SUI::Scaled(8.0f), TopHeight));
        SUI::SameLine(8.0f);
        DrawProjectDetails(Data, Application, FVector2(DetailsPixels, TopHeight));
    }
    DrawOutput(Data, FVector2(Available.X, OutputPixels));
}

void SProjectBrowser::DrawProjectList(FProjectBrowserData& Data, FVector2 Size)
{
    SUI::BeginPanel("ProjectList", Size, EUISurface::Panel);
    if (Data.Projects.IsEmpty())
    {
        SUI::Space(8.0f);
        SUI::TextWrapped("No projects yet. Create one with New Project, or open an existing .project file with Open Project File…", EUITone::Muted);
        SUI::EndPanel();
        return;
    }

    // Rows only: a picture with initials, the name above the folder, and the status
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Project"), FUIColumn::Fixed("Status", 150.0f)};
    if (SUI::BeginTable("Projects", Columns, 0.0f, false))
    {
        int32 Shown = 0;
        for (int32 Index = 0; Index < Data.Projects.Num(); ++Index)
        {
            if (FProjectBrowser::IsShown(Data, Data.Projects[Index]))
            {
                DrawProjectRow(Data, Index);
                ++Shown;
            }
        }
        SUI::EndTable();
        if (Shown == 0)
        {
            SUI::Space(16.0f);
            SUI::Text(FString::Format("No project matches '{}'.", Data.Search), EUITone::Faint);
        }
    }
    SUI::EndPanel();
}

void SProjectBrowser::DrawProjectRow(FProjectBrowserData& Data, int32 Index)
{
    // A tall row; a copy of the project is used since opening it lists the projects again
    const FProjectEntry Project = Data.Projects[Index];
    SUI::TableRow(40.0f);
    SUI::TableColumn();
    if (SUI::SelectableRow(Project.File, Index == Data.SelectedProject))
    {
        FProjectBrowser::SelectProject(Data, Index);
    }
    if (SUI::WasDoubleClicked() && Project.bExists && !FProjectBrowser::IsBuilding(Data))
    {
        FProjectBrowser::OpenProject(Data, Project.File, EBuildTarget::Editor);
    }
    SUI::Tooltip(FString::Format("{}\nClick to select. Double-click to open it in the editor.", Project.Name));

    SUI::AlignMiddle(SUI::Scaled(30.0f));
    if (const uint64 Icon = FProjectBrowser::GetIconId(Data, Project); Icon != 0)
    {
        SUI::Image(Icon, FVector2(SUI::Scaled(30.0f), SUI::Scaled(30.0f)));
    }
    else
    {
        SUI::InitialsTile(FProjectBrowserText::GetInitials(Project.Name), FProjectBrowser::GetTileColor(Project.Name), 30.0f);
    }
    SUI::SameLine(10.0f);
    SUI::BeginMiddle("Name");
    SUI::Heading(Project.Name);
    SUI::TextInFont(FProjectBrowserText::ShortenPath(Data, Project.Directory), EUIFont::MonoSmall, EUITone::Faint);
    SUI::EndMiddle("Name");
    SUI::Tooltip(Project.File);

    SUI::TableColumn();
    const FProjectStatus Status = FProjectBrowser::GetStatus(Data, Project);
    SUI::BeginMiddle("Status");
    SUI::AlignRight(SUI::MeasureText(Status.Text, EUIFont::Section) + SUI::Scaled(14.0f));
    SUI::Badge(Status.Text, Status.Tone);
    const FString Opened = FProjectBrowserText::FormatOpenedTime(Project.OpenedAt);
    SUI::AlignRight(SUI::MeasureText(Opened, EUIFont::Small));
    SUI::TextInFont(Opened, EUIFont::Small, EUITone::Faint);
    SUI::EndMiddle("Status");
}

void SProjectBrowser::DrawProjectDetails(FProjectBrowserData& Data, MApplication& Application, FVector2 Size)
{
    SUI::BeginPanel("Details", Size, EUISurface::Panel);
    const FProjectEntry* const Selected = FProjectBrowser::GetSelectedProject(Data);
    if (Selected == nullptr)
    {
        SUI::Space(8.0f);
        SUI::TextWrapped("Select a project to see its details.", EUITone::Faint);
        SUI::EndPanel();
        return;
    }

    // A copy, since the actions may list the projects again
    const FProjectEntry Project = *Selected;
    DrawProjectPicture(Data, Project);
    SUI::Heading(Project.Name);
    SUI::TextWrapped(Project.Description.IsEmpty() ? FStringView("No description.") : FStringView(Project.Description), EUITone::Muted);
    SUI::Space(2.0f);
    DrawProjectProperties(Data, Project);
    DrawConfiguration(Data);
    if (DrawProjectActions(Data, Application, Project) && Project.bHasCode)
    {
        SUI::Space(4.0f);
        SUI::CommandLine(FProjectBrowserText::GetBuildCommand(Data, Project));
    }
    SUI::EndPanel();
}

void SProjectBrowser::DrawProjectProperties(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    if (SUI::BeginProperties("ProjectProperties"))
    {
        const FStringView Dash = "—";
        SUI::Property("Id");
        SUI::TextInFont(Project.Id.IsEmpty() ? Dash : FStringView(Project.Id), EUIFont::MonoSmall);
        SUI::Property("Version");
        SUI::Text(Project.Version.IsEmpty() ? Dash : FStringView(Project.Version));
        SUI::Property("Startup scene");
        SUI::Text(Project.bHasStartupScene ? "Yes" : "None", Project.bHasStartupScene ? EUITone::Normal : EUITone::Faint);
        SUI::Property("Folder");
        SUI::TextMono(FProjectBrowserText::ShortenPath(Data, Project.Directory));
        SUI::Tooltip(Project.Directory);
        SUI::EndProperties();
    }
}

void SProjectBrowser::DrawConfiguration(FProjectBrowserData& Data)
{
    // The configuration takes the whole width, without a label
    int32 Configuration = FProjectBrowser::GetConfiguration(Data);
    static constexpr FStringView ConfigurationTips[] = {
        "Debug\nSlow, but a debugger can follow each line.",
        "Development\nFast, with checks and the debug tools.",
        "Shipping\nWhat players get: no debug tools and no checks.",
    };
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsBuilding(Data));
        if (SUI::Segmented("Configuration", MProjectBuildTask::Configurations, Configuration, ConfigurationTips, SUI::GetAvailableSize().X))
        {
            FProjectBrowser::SetConfiguration(Data, Configuration);
        }
    }
}

bool SProjectBrowser::DrawProjectActions(FProjectBrowserData& Data, MApplication& Application, const FProjectEntry& Project)
{
    // Open in Editor, or Find Project File when the project is gone; then the game and the other actions
    if (!Project.bExists)
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsChoosingProject(Data));
        if (SUI::WideButton("Find Project File…"))
        {
            FProjectBrowser::LocateSelectedProject(Data, Application);
        }
        SUI::Tooltip("The project file was moved or deleted. Find its .project file, and the list follows it.");
    }
    else
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsBuilding(Data));
        if (SUI::WideButton(FProjectBrowser::IsBuilding(Data) ? "Building…" : "Open in Editor", EUIButton::Primary))
        {
            FProjectBrowser::OpenProject(Data, Project.File, EBuildTarget::Editor);
        }
        SUI::Tooltip("Opens the project's editor. A project with C++ is built first. Shipping builds have no editor, so a Development build opens.");
    }
    const float MoreWidth = SUI::GetFieldHeight() + SUI::GetItemSpacing().X;
    {
        const SUIDisabledScope Disabled(!Project.bExists || FProjectBrowser::IsBuilding(Data));
        if (SUI::WideButton(Project.bHasCode ? "Build and Play Game" : "Play Game", EUIButton::Secondary, EUIIcon::Play, MoreWidth))
        {
            FProjectBrowser::OpenProject(Data, Project.File);
        }
    }
    SUI::Tooltip(Project.bHasCode ? "Builds your C++ (can take minutes), then starts the game." : "Starts the game in its own window.");
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Ellipsis,
            Project.bHasCode ? "More: Open Code in IDE, Show in File Manager, Remove from List" : "More: Show in File Manager, Remove from List",
            EUIButton::Secondary))
    {
        SUI::OpenPopupMenu("ProjectActions");
    }
    if (SUI::BeginPopupMenu("ProjectActions"))
    {
        if (Project.bHasCode)
        {
            if (SUI::MenuItem("Open Code in IDE", "", false, Project.bExists && !FProjectBrowser::IsBuilding(Data)))
            {
                FProjectBrowser::OpenSelectedCode(Data);
            }
            SUI::Tooltip("Writes the solution, then opens your IDE.");
        }
        if (SUI::MenuItem("Show in File Manager", "", false, Project.bExists))
        {
            FProjectBrowser::ShowSelectedInFolder(Data);
        }
        if (SUI::MenuItem("Remove from List", "", false, !FProjectBrowser::IsBuilding(Data)))
        {
            SUI::OpenConfirm("RemoveProject");
        }
        SUI::EndPopupMenu();
    }
    if (SUI::ConfirmDialog("RemoveProject", FString::Format("Remove {} from the list?", Project.Name),
            "The launcher forgets the project. Its files stay where they are, and Open Project File… brings it back.", "Remove", EUIButton::Danger)
        == EUIConfirm::Confirmed)
    {
        FProjectBrowser::RemoveSelectedProject(Data);
        return false;
    }
    return true;
}

void SProjectBrowser::DrawProjectPicture(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    // A picture area with a faint grid: the project's color in the middle, and a note
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("Picture", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(100.0f)));
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = SUI::Scaled(4.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Picture, Rounding);
    const FColor GridColor = Colors.Accent.WithAlpha(18);
    const float Cell = SUI::Scaled(24.0f);
    for (float X = Cell; X < Size.X; X += Cell)
    {
        Canvas.Line(FVector2(X, 0.0f), FVector2(X, Size.Y), GridColor);
    }
    for (float Y = Cell; Y < Size.Y; Y += Cell)
    {
        Canvas.Line(FVector2(0.0f, Y), FVector2(Size.X, Y), GridColor);
    }
    Canvas.StrokeRect(FVector2::Zero(), Size, Colors.LineSoft, 1.0f, Rounding);

    // Its icon, or a square in its color
    const uint64 Icon = FProjectBrowser::GetIconId(Data, Project);
    const float Square = SUI::Scaled(Icon != 0 ? 72.0f : 22.0f);
    const FVector2 SquareMin = (Size - FVector2(Square, Square)) * 0.5f;
    const FVector2 SquareMax = SquareMin + FVector2(Square, Square);
    if (Icon != 0)
    {
        Canvas.Image(Icon, SquareMin, SquareMax);
    }
    else
    {
        Canvas.FillRect(SquareMin, SquareMax, Project.bExists ? Colors.Accent : Colors.ControlLine, SUI::Scaled(3.0f));
    }
    if (!Project.bExists)
    {
        const SUIFontScope Small(EUIFont::Small);
        const float Bottom = Size.Y - SUI::GetLineHeight(EUIFont::Small) - SUI::Scaled(6.0f);
        Canvas.Text(FVector2(SUI::Scaled(8.0f), Bottom), "The folder was moved or deleted", Colors.TextFaint);
    }
}
void SProjectBrowser::DrawOutput(FProjectBrowserData& Data, FVector2 Size)
{
    SUI::BeginPanel("Output", Size, EUISurface::Field);

    // The header: the name, the state in its color, the progress, and Cancel while a build runs
    const FOutputView Output = FProjectBrowserText::GetOutput(Data);
    SUI::TextInFont("Output", EUIFont::Strong);
    SUI::SameLine(10.0f);
    SUI::Text(Output.State, Output.StateTone);
    SUI::SameLine(10.0f);
    const float CancelWidth = Output.bCanCancel ? SUI::GetButtonWidth("Cancel Build") + SUI::GetItemSpacing().X : 0.0f;
    {
        const SUICanvas Track("Progress", FVector2(FMath::Min(SUI::Scaled(260.0f),
            FMath::Max(SUI::GetAvailableSize().X - CancelWidth, 1.0f)), SUI::GetLineHeight(EUIFont::Text)));
        const FVector2 TrackSize = Track.GetSize();
        const float Top = (TrackSize.Y - SUI::Scaled(4.0f)) * 0.5f;
        Track.FillRect(FVector2(0.0f, Top), FVector2(TrackSize.X, Top + SUI::Scaled(4.0f)),
            SUI::GetStyle().Colors.LineSoft, SUI::Scaled(2.0f));
        if (Output.Progress > 0.0f)
        {
            Track.FillRect(FVector2(0.0f, Top), FVector2(TrackSize.X * FMath::Clamp(Output.Progress, 0.0f, 1.0f),
                Top + SUI::Scaled(4.0f)), FUIStyles::GetToneColor(SUI::GetStyle(), Output.BarTone), SUI::Scaled(2.0f));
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
        SUI::Tooltip("Cancel Build\nStops the build that is running.");
    }
    SUI::Separator();

    SUI::BeginLog("BuildLog", FVector2(0.0f, 0.0f), EUILog::Plain);
    for (const FOutputLine& Line : Data.OutputLines)
    {
        SUI::LogLine(Line.Text, Line.Tone);
    }
    SUI::EndLog(true);
    SUI::EndPanel();
}
