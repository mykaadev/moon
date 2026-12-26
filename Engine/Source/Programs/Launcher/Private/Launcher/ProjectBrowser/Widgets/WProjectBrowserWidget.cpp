#include "Launcher/ProjectBrowser/Widgets/WProjectBrowserWidget.h"

#include "Application/Objects/MApplication.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.h"
#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserTextLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

void WProjectBrowserWidget::Draw(FProjectBrowserData& Data, MApplication& Application)
{
    for (const FBrowserNotice& Notice : LProjectBrowserLibrary::TakeNotices(Data))
    {
        LUILibrary::Notify(Notice.Type, Notice.Text);
    }

    LUILibrary::BeginFullWindow("Launcher");
    const bool bCompact = LUILibrary::GetAvailableSize().X < LUILibrary::Scaled(CompactSidebarBelowWidth);
    const FVector2 Available = LUILibrary::GetAvailableSize();

    LUILibrary::BeginPanel("Sidebar", FVector2(LUILibrary::Scaled(bCompact ? CompactSidebarWidth : SidebarWidth), Available.Y),
        EUISurface::Chrome, false);
    DrawSidebar(Data, bCompact);
    LUILibrary::EndPanel();

    LUILibrary::SameLine(0.0f);
    LUILibrary::BeginPanel("Main", FVector2(0.0f, Available.Y), EUISurface::Base, false);
    switch (Data.View)
    {
    case EBrowserView::Projects:   DrawProjectsView(Data, Application); break;
    case EBrowserView::NewProject: DrawNewProjectView(Data, Application); break;
    case EBrowserView::Templates:  DrawTemplatesView(Data); break;
    }
    LUILibrary::EndPanel();
    LUILibrary::EndFullWindow();
}

void WProjectBrowserWidget::DrawSidebar(FProjectBrowserData& Data, bool bCompact)
{
    // The brand: the moon, the name and the engine's version and build
    LUILibrary::Space(4.0f);
    if (bCompact)
    {
        LUILibrary::Icon(EUIIcon::Moon, EUITone::Accent);
    }
    else
    {
        LUILibrary::Indent(6.0f);
        LUILibrary::TextInFont(LUILibrary::IconText(EUIIcon::Moon), EUIFont::Title, EUITone::Accent);
        LUILibrary::SameLine(10.0f);
        LUILibrary::BeginGroup();
        LUILibrary::Heading("Moon");
        LUILibrary::TextInFont(FString::Format("Engine {} · {}", ENGINE_VERSION_TEXT, LBuildLibrary::GetConfigurationName()), EUIFont::Small, EUITone::Faint);
        LUILibrary::EndGroup();
        LUILibrary::Unindent(6.0f);
    }
    LUILibrary::Space(12.0f);

    struct FNavEntry
    {
        FUIIcon Icon;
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
        if (bCompact ? LUILibrary::IconButton(Entry.Icon, Entry.Label, bSelected ? EUIButton::Secondary : EUIButton::Ghost) : LUILibrary::NavItem(Entry.Icon, Entry.Label, bSelected))
        {
            LProjectBrowserLibrary::SetView(Data, Entry.Target);
        }
    }
    const bool bOpenDocs = bCompact ? LUILibrary::IconButton(EUIIcon::BookOpen, "Documentation") : LUILibrary::NavItem(EUIIcon::BookOpen, "Documentation", false);
    if (!bCompact)
    {
        LUILibrary::Tooltip("Documentation\nOpens the moon website in your browser.");
    }
    if (bOpenDocs)
    {
        LProjectBrowserLibrary::OpenDocumentation(Data);
    }

    if (!bCompact)
    {
        DrawToolchain(Data);
    }
}

void WProjectBrowserWidget::DrawToolchain(const FProjectBrowserData& Data)
{
    // The card sits at the bottom of the sidebar
    const TArray<FToolchainLine> Lines = LProjectBrowserLibrary::GetToolchain();
    const float LineHeight = LUILibrary::GetLineHeight(EUIFont::Text) + LUILibrary::GetItemSpacing().Y;
    const float CardHeight = LUILibrary::Scaled(16.0f) + LUILibrary::GetLineHeight(EUIFont::Section) + LineHeight * static_cast<float>(Lines.Num()) + LUILibrary::GetLineHeight(EUIFont::MonoSmall) + LUILibrary::Scaled(14.0f);
    LUILibrary::Space(LMathLibrary::Max(0.0f, LUILibrary::GetAvailableSize().Y - CardHeight - LUILibrary::GetItemSpacing().Y * 2.0f) / LUILibrary::Scaled(1.0f));

    LUILibrary::BeginPanel("Toolchain", FVector2(0.0f, CardHeight), EUISurface::Chrome);
    LUILibrary::SectionLabel("Toolchain");
    for (const FToolchainLine& Line : Lines)
    {
        LUILibrary::Icon(Line.bGood ? EUIIcon::Check : EUIIcon::TriangleAlert, Line.bGood ? EUITone::Ok : EUITone::Warning);
        LUILibrary::SameLine(6.0f);
        LUILibrary::Text(Line.Text);
    }
    LUILibrary::Separator();
    LUILibrary::TextInFont(LProjectBrowserTextLibrary::ShortenPath(Data, Data.EngineDirectory), EUIFont::MonoSmall, EUITone::Faint);
    LUILibrary::Tooltip(Data.EngineDirectory);
    LUILibrary::EndPanel();
}

void WProjectBrowserWidget::DrawProjectsView(FProjectBrowserData& Data, MApplication& Application)
{
    // One row: the title and the count, then the search and the actions on the right
    static constexpr FStringView OpenOtherLabel = "Open Project File…";
    LUILibrary::Space(4.0f);
    LUILibrary::Title("Projects");
    LUILibrary::SameLine(10.0f);
    LUILibrary::AlignToFields();
    LUILibrary::Text(FString::Format("{}", Data.Projects.Num()), EUITone::Faint);

    const float Spacing = LUILibrary::GetItemSpacing().X;
    const float ActionsWidth = LUILibrary::Scaled(SearchWidth) + LUILibrary::GetButtonWidth(OpenOtherLabel) + LUILibrary::GetButtonWidth("New Project", EUIIcon::Plus) + Spacing * 2.0f;
    LUILibrary::SameLine();
    if (LUILibrary::GetAvailableSize().X < ActionsWidth)
    {
        // A narrow window puts the search and the actions on their own row
        LUILibrary::Space(0.0f);
    }
    LUILibrary::AlignRight(ActionsWidth);
    LUILibrary::SetNextWidth(LUILibrary::Scaled(SearchWidth));
    FString Search = Data.Search;
    if (LUILibrary::SearchBox("ProjectSearch", Search, "Search projects"))
    {
        LProjectBrowserLibrary::SetSearch(Data, Search);
    }
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(LProjectBrowserLibrary::IsChoosingProject(Data) || LProjectBrowserLibrary::IsBuilding(Data));
        if (LUILibrary::Button(OpenOtherLabel))
        {
            LProjectBrowserLibrary::OpenOther(Data, Application);
        }
        LUILibrary::Tooltip("Open Project File\nPicks a .project file and opens it in the editor.");
    }
    LUILibrary::SameLine();
    if (LUILibrary::Button("New Project", EUIButton::Primary, EUIIcon::Plus))
    {
        LProjectBrowserLibrary::SetView(Data, EBrowserView::NewProject);
    }
    LUILibrary::Tooltip("New Project\nShows the templates to start a new project from.");
    LUILibrary::Space(6.0f);

    // Each panel is followed by the item spacing, so the heights leave room for it
    const FVector2 Available = LUILibrary::GetAvailableSize();
    const float Gap = LUILibrary::GetItemSpacing().Y;
    const float OutputPixels = LMathLibrary::Min(LUILibrary::Scaled(OutputHeight), Available.Y * 0.4f);
    const float TopHeight = Available.Y - OutputPixels - Gap * 2.0f;
    const bool bStacked = Available.X < LUILibrary::Scaled(StackedDetailsBelowWidth);

    if (bStacked)
    {
        DrawProjectList(Data, FVector2(Available.X, (TopHeight - Gap) * 0.45f));
        DrawProjectDetails(Data, Application, FVector2(Available.X, (TopHeight - Gap) * 0.55f));
    }
    else
    {
        const float DetailsPixels = LUILibrary::Scaled(DetailsWidth);
        DrawProjectList(Data, FVector2(Available.X - DetailsPixels - LUILibrary::Scaled(8.0f), TopHeight));
        LUILibrary::SameLine(8.0f);
        DrawProjectDetails(Data, Application, FVector2(DetailsPixels, TopHeight));
    }
    DrawOutput(Data, FVector2(Available.X, OutputPixels));
}

void WProjectBrowserWidget::DrawProjectList(FProjectBrowserData& Data, FVector2 Size)
{
    LUILibrary::BeginPanel("ProjectList", Size, EUISurface::Panel);
    if (Data.Projects.IsEmpty())
    {
        LUILibrary::Space(8.0f);
        LUILibrary::TextWrapped("No projects yet. Create one with New Project, or open an existing .project file with Open Project File…", EUITone::Muted);
        LUILibrary::EndPanel();
        return;
    }

    // Rows only: a picture with initials, the name above the folder, and the status
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Project"), FUIColumn::Fixed("Status", 150.0f)};
    if (LUILibrary::BeginTable("Projects", Columns, 0.0f, false))
    {
        int32 Shown = 0;
        for (int32 Index = 0; Index < Data.Projects.Num(); ++Index)
        {
            if (LProjectBrowserLibrary::IsShown(Data, Data.Projects[Index]))
            {
                DrawProjectRow(Data, Index);
                ++Shown;
            }
        }
        LUILibrary::EndTable();
        if (Shown == 0)
        {
            LUILibrary::Space(16.0f);
            LUILibrary::Text(FString::Format("No project matches '{}'.", Data.Search), EUITone::Faint);
        }
    }
    LUILibrary::EndPanel();
}

void WProjectBrowserWidget::DrawProjectRow(FProjectBrowserData& Data, int32 Index)
{
    // A tall row; a copy of the project is used since opening it lists the projects again
    const FProjectEntry Project = Data.Projects[Index];
    LUILibrary::TableRow(40.0f);
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(Project.File, Index == Data.SelectedProject))
    {
        LProjectBrowserLibrary::SelectProject(Data, Index);
    }
    if (LUILibrary::WasDoubleClicked() && Project.bExists && !LProjectBrowserLibrary::IsBuilding(Data))
    {
        LProjectBrowserLibrary::OpenProject(Data, Project.File, EBuildTarget::Editor);
    }
    LUILibrary::Tooltip(FString::Format("{}\nClick to select. Double-click to open it in the editor.", Project.Name));

    LUILibrary::AlignMiddle(LUILibrary::Scaled(30.0f));
    if (const uint64 Icon = LProjectBrowserLibrary::GetIconId(Data, Project); Icon != 0)
    {
        LUILibrary::Image(Icon, FVector2(LUILibrary::Scaled(30.0f), LUILibrary::Scaled(30.0f)));
    }
    else
    {
        LUILibrary::InitialsTile(LProjectBrowserTextLibrary::GetInitials(Project.Name), LProjectBrowserLibrary::GetTileColor(Project.Name), 30.0f);
    }
    LUILibrary::SameLine(10.0f);
    LUILibrary::BeginMiddle("Name");
    LUILibrary::Heading(Project.Name);
    LUILibrary::TextInFont(LProjectBrowserTextLibrary::ShortenPath(Data, Project.Directory), EUIFont::MonoSmall, EUITone::Faint);
    LUILibrary::EndMiddle("Name");
    LUILibrary::Tooltip(Project.File);

    LUILibrary::TableColumn();
    const FProjectStatus Status = LProjectBrowserLibrary::GetStatus(Data, Project);
    LUILibrary::BeginMiddle("Status");
    LUILibrary::AlignRight(LUILibrary::MeasureText(Status.Text, EUIFont::Section) + LUILibrary::Scaled(14.0f));
    LUILibrary::Badge(Status.Text, Status.Tone);
    const FString Opened = LProjectBrowserTextLibrary::FormatOpenedTime(Project.OpenedAt);
    LUILibrary::AlignRight(LUILibrary::MeasureText(Opened, EUIFont::Small));
    LUILibrary::TextInFont(Opened, EUIFont::Small, EUITone::Faint);
    LUILibrary::EndMiddle("Status");
}

void WProjectBrowserWidget::DrawProjectDetails(FProjectBrowserData& Data, MApplication& Application, FVector2 Size)
{
    LUILibrary::BeginPanel("Details", Size, EUISurface::Panel);
    const FProjectEntry* const Selected = LProjectBrowserLibrary::GetSelectedProject(Data);
    if (Selected == nullptr)
    {
        LUILibrary::Space(8.0f);
        LUILibrary::TextWrapped("Select a project to see its details.", EUITone::Faint);
        LUILibrary::EndPanel();
        return;
    }

    // A copy, since the actions may list the projects again
    const FProjectEntry Project = *Selected;
    DrawProjectPicture(Data, Project);
    LUILibrary::Heading(Project.Name);
    LUILibrary::TextWrapped(Project.Description.IsEmpty() ? FStringView("No description.") : FStringView(Project.Description), EUITone::Muted);
    LUILibrary::Space(2.0f);
    DrawProjectProperties(Data, Project);
    DrawConfiguration(Data);
    if (DrawProjectActions(Data, Application, Project) && Project.bHasCode)
    {
        LUILibrary::Space(4.0f);
        LUILibrary::CommandLine(LProjectBrowserTextLibrary::GetBuildCommand(Data, Project));
    }
    LUILibrary::EndPanel();
}

void WProjectBrowserWidget::DrawProjectProperties(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    if (LUILibrary::BeginProperties("ProjectProperties"))
    {
        const FStringView Dash = "—";
        LUILibrary::Property("Id");
        LUILibrary::TextInFont(Project.Id.IsEmpty() ? Dash : FStringView(Project.Id), EUIFont::MonoSmall);
        LUILibrary::Property("Version");
        LUILibrary::Text(Project.Version.IsEmpty() ? Dash : FStringView(Project.Version));
        LUILibrary::Property("Startup scene");
        LUILibrary::Text(Project.bHasStartupScene ? "Yes" : "None", Project.bHasStartupScene ? EUITone::Normal : EUITone::Faint);
        LUILibrary::Property("Folder");
        LUILibrary::TextMono(LProjectBrowserTextLibrary::ShortenPath(Data, Project.Directory));
        LUILibrary::Tooltip(Project.Directory);
        LUILibrary::EndProperties();
    }
}

void WProjectBrowserWidget::DrawConfiguration(FProjectBrowserData& Data)
{
    // The configuration takes the whole width, without a label
    int32 Configuration = LProjectBrowserLibrary::GetConfiguration(Data);
    static constexpr FStringView ConfigurationTips[] = {
        "Debug\nSlow, but a debugger can follow each line.",
        "Development\nFast, with checks and the debug tools.",
        "Shipping\nWhat players get: no debug tools and no checks.",
    };
    {
        const MUIDisabledScope Disabled(LProjectBrowserLibrary::IsBuilding(Data));
        if (LUILibrary::Segmented("Configuration", MProjectBuildTask::Configurations, Configuration, ConfigurationTips, LUILibrary::GetAvailableSize().X))
        {
            LProjectBrowserLibrary::SetConfiguration(Data, Configuration);
        }
    }
}

bool WProjectBrowserWidget::DrawProjectActions(FProjectBrowserData& Data, MApplication& Application, const FProjectEntry& Project)
{
    // Open in Editor, or Find Project File when the project is gone; then the game and the other actions
    if (!Project.bExists)
    {
        const MUIDisabledScope Disabled(LProjectBrowserLibrary::IsChoosingProject(Data));
        if (LUILibrary::WideButton("Find Project File…"))
        {
            LProjectBrowserLibrary::LocateSelectedProject(Data, Application);
        }
        LUILibrary::Tooltip("The project file was moved or deleted. Find its .project file, and the list follows it.");
    }
    else
    {
        const MUIDisabledScope Disabled(LProjectBrowserLibrary::IsBuilding(Data));
        if (LUILibrary::WideButton(LProjectBrowserLibrary::IsBuilding(Data) ? "Building…" : "Open in Editor", EUIButton::Primary))
        {
            LProjectBrowserLibrary::OpenProject(Data, Project.File, EBuildTarget::Editor);
        }
        LUILibrary::Tooltip("Opens the project's editor. A project with C++ is built first. Shipping builds have no editor, so a Development build opens.");
    }
    const float MoreWidth = LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().X;
    {
        const MUIDisabledScope Disabled(!Project.bExists || LProjectBrowserLibrary::IsBuilding(Data));
        if (LUILibrary::WideButton(Project.bHasCode ? "Build and Play Game" : "Play Game", EUIButton::Secondary, EUIIcon::Play, MoreWidth))
        {
            LProjectBrowserLibrary::OpenProject(Data, Project.File);
        }
    }
    LUILibrary::Tooltip(Project.bHasCode ? "Builds your C++ (can take minutes), then starts the game." : "Starts the game in its own window.");
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Ellipsis,
            Project.bHasCode ? "More: Open Code in IDE, Show in File Manager, Remove from List" : "More: Show in File Manager, Remove from List",
            EUIButton::Secondary))
    {
        LUILibrary::OpenPopupMenu("ProjectActions");
    }
    if (LUILibrary::BeginPopupMenu("ProjectActions"))
    {
        if (Project.bHasCode)
        {
            if (LUILibrary::MenuItem("Open Code in IDE", "", false, Project.bExists && !LProjectBrowserLibrary::IsBuilding(Data)))
            {
                LProjectBrowserLibrary::OpenSelectedCode(Data);
            }
            LUILibrary::Tooltip("Writes the solution, then opens your IDE.");
        }
        if (LUILibrary::MenuItem("Show in File Manager", "", false, Project.bExists))
        {
            LProjectBrowserLibrary::ShowSelectedInFolder(Data);
        }
        if (LUILibrary::MenuItem("Remove from List", "", false, !LProjectBrowserLibrary::IsBuilding(Data)))
        {
            LUILibrary::OpenConfirm("RemoveProject");
        }
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::ConfirmDialog("RemoveProject", FString::Format("Remove {} from the list?", Project.Name),
            "The launcher forgets the project. Its files stay where they are, and Open Project File… brings it back.", "Remove", EUIButton::Danger)
        == EUIConfirm::Confirmed)
    {
        LProjectBrowserLibrary::RemoveSelectedProject(Data);
        return false;
    }
    return true;
}

void WProjectBrowserWidget::DrawProjectPicture(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    // A picture area with a faint grid: the project's color in the middle, and a note
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Canvas("Picture", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(100.0f)));
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = LUILibrary::Scaled(4.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Colors.Picture, Rounding);
    const FColor GridColor = Colors.Accent.WithAlpha(18);
    const float Cell = LUILibrary::Scaled(24.0f);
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
    const uint64 Icon = LProjectBrowserLibrary::GetIconId(Data, Project);
    const float Square = LUILibrary::Scaled(Icon != 0 ? 72.0f : 22.0f);
    const FVector2 SquareMin = (Size - FVector2(Square, Square)) * 0.5f;
    const FVector2 SquareMax = SquareMin + FVector2(Square, Square);
    if (Icon != 0)
    {
        Canvas.Image(Icon, SquareMin, SquareMax);
    }
    else
    {
        Canvas.FillRect(SquareMin, SquareMax, Project.bExists ? Colors.Accent : Colors.ControlLine, LUILibrary::Scaled(3.0f));
    }
    if (!Project.bExists)
    {
        const MUIFontScope Small(EUIFont::Small);
        const float Bottom = Size.Y - LUILibrary::GetLineHeight(EUIFont::Small) - LUILibrary::Scaled(6.0f);
        Canvas.Text(FVector2(LUILibrary::Scaled(8.0f), Bottom), "The folder was moved or deleted", Colors.TextFaint);
    }
}
void WProjectBrowserWidget::DrawOutput(FProjectBrowserData& Data, FVector2 Size)
{
    LUILibrary::BeginPanel("Output", Size, EUISurface::Field);

    // The header: the name, the state in its color, the progress, and Cancel while a build runs
    const FOutputView Output = LProjectBrowserTextLibrary::GetOutput(Data);
    LUILibrary::TextInFont("Output", EUIFont::Strong);
    LUILibrary::SameLine(10.0f);
    LUILibrary::Text(Output.State, Output.StateTone);
    LUILibrary::SameLine(10.0f);
    const float CancelWidth = Output.bCanCancel ? LUILibrary::GetButtonWidth("Cancel Build") + LUILibrary::GetItemSpacing().X : 0.0f;
    {
        const WUICanvasWidget Track("Progress", FVector2(LMathLibrary::Min(LUILibrary::Scaled(260.0f),
            LMathLibrary::Max(LUILibrary::GetAvailableSize().X - CancelWidth, 1.0f)), LUILibrary::GetLineHeight(EUIFont::Text)));
        const FVector2 TrackSize = Track.GetSize();
        const float Top = (TrackSize.Y - LUILibrary::Scaled(4.0f)) * 0.5f;
        Track.FillRect(FVector2(0.0f, Top), FVector2(TrackSize.X, Top + LUILibrary::Scaled(4.0f)),
            LUILibrary::GetStyle().Colors.LineSoft, LUILibrary::Scaled(2.0f));
        if (Output.Progress > 0.0f)
        {
            Track.FillRect(FVector2(0.0f, Top), FVector2(TrackSize.X * LMathLibrary::Clamp(Output.Progress, 0.0f, 1.0f),
                Top + LUILibrary::Scaled(4.0f)), LUIStylesLibrary::GetToneColor(LUILibrary::GetStyle(), Output.BarTone), LUILibrary::Scaled(2.0f));
        }
    }
    if (Output.bCanCancel)
    {
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Cancel Build"));
        if (LUILibrary::Button("Cancel Build"))
        {
            LProjectBrowserLibrary::CancelBuild(Data);
        }
        LUILibrary::Tooltip("Cancel Build\nStops the build that is running.");
    }
    LUILibrary::Separator();

    LUILibrary::BeginLog("BuildLog", FVector2(0.0f, 0.0f), EUILog::Plain);
    for (const FOutputLine& Line : Data.OutputLines)
    {
        LUILibrary::LogLine(Line.Text, Line.Tone);
    }
    LUILibrary::EndLog(true);
    LUILibrary::EndPanel();
}
