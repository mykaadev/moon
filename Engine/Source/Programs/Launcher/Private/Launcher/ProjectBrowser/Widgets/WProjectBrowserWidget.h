#pragma once

#include "Core/CoreMinimal.h"
#include "Launcher/ProjectBrowser/Types/FProjectBrowserData.h"

// The launcher's window: sidebar, Projects page, New Project form and Templates page
class WProjectBrowserWidget final
{
public: // Functions
    WProjectBrowserWidget() = delete;

    /** Draws the whole window over Data, and shows the messages the library left */
    static void Draw(FProjectBrowserData& Data, class MApplication& Application);

private: // Functions
    /** The sidebar: the brand, the pages and, when wide, the toolchain card */
    static void DrawSidebar(FProjectBrowserData& Data, bool bCompact);

    /** The card at the bottom of the sidebar that says what built the launcher */
    static void DrawToolchain(const FProjectBrowserData& Data);

    /** The Projects page */
    static void DrawProjectsView(FProjectBrowserData& Data, class MApplication& Application);

    /** The list of recent projects */
    static void DrawProjectList(FProjectBrowserData& Data, FVector2 Size);

    /** The selected project's picture, facts and actions */
    static void DrawProjectDetails(FProjectBrowserData& Data, class MApplication& Application, FVector2 Size);

    /** The row of the project at Index of the list */
    static void DrawProjectRow(FProjectBrowserData& Data, int32 Index);

    /** The selected project's id, version, startup scene and folder */
    static void DrawProjectProperties(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The build configuration's switch */
    static void DrawConfiguration(FProjectBrowserData& Data);

    /** The buttons that build, open and remove Project; false once it was removed */
    [[nodiscard]] static bool DrawProjectActions(FProjectBrowserData& Data, class MApplication& Application, const FProjectEntry& Project);

    /** The icon of a project on a faint grid, or a square in its color */
    static void DrawProjectPicture(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The build output: the state, the progress and the log */
    static void DrawOutput(FProjectBrowserData& Data, FVector2 Size);

    /** The New Project page: the templates, the form and what it will make */
    static void DrawNewProjectView(FProjectBrowserData& Data, class MApplication& Application);

    /** The new project's name, folder and description, with Create and Cancel */
    static void DrawNewProjectForm(FProjectBrowserData& Data, class MApplication& Application, FVector2 Size);

    /** Draws the new project's name field, with why it cannot be used (Check) or what it becomes */
    static void DrawNewProjectName(FProjectBrowserData& Data, const TResult<void>& Check);

    /** Draws the new project's folder field and its Browse button */
    static void DrawNewProjectFolder(FProjectBrowserData& Data, class MApplication& Application);

    /** What the form will make: the files and the command line */
    static void DrawNewProjectPreview(const FProjectBrowserData& Data);

    /** The Templates page */
    static void DrawTemplatesView(FProjectBrowserData& Data);

    /** The template cards of the New Project page */
    static void DrawTemplateGrid(FProjectBrowserData& Data);

    /** A small template card; true when clicked */
    [[nodiscard]] static bool DrawTemplateCard(
        const FProjectBrowserData& Data, const FProjectTemplate& Template, bool bSelected, float Width);

    /** A large template card of the Templates page; true when its button is pressed */
    [[nodiscard]] static bool DrawTemplateDetails(const FProjectBrowserData& Data, const FProjectTemplate& Template, float Width);

    /** The picture of Template between Min and Max of Canvas, cut to fit */
    static void DrawTemplatePicture(const class WUICanvasWidget& Canvas, const FProjectBrowserData& Data, const FProjectTemplate& Template,
        FVector2 Min, FVector2 Max);

    /** How many cards at least MinWidth wide fit side by side in Available */
    [[nodiscard]] static int32 GetCardColumns(float Available, float MinWidth);

    /** The width of each of Columns cards that fill Available */
    [[nodiscard]] static float GetCardWidth(float Available, int32 Columns);

private: // Variables
    /** Below this window width, the sidebar shows icons only */
    static constexpr float CompactSidebarBelowWidth = 760.0f;

    /** Below this width, the details sit under the list instead of beside it */
    static constexpr float StackedDetailsBelowWidth = 600.0f;

    /** The sidebar's width */
    static constexpr float SidebarWidth = 220.0f;

    /** The sidebar's width when it shows icons only */
    static constexpr float CompactSidebarWidth = 48.0f;

    /** The width of the details beside the list */
    static constexpr float DetailsWidth = 320.0f;

    /** The height of the build output */
    static constexpr float OutputHeight = 210.0f;

    /** The width of the project search */
    static constexpr float SearchWidth = 240.0f;

    /** The gap between template cards */
    static constexpr float CardGap = 10.0f;
};
