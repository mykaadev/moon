#pragma once

#include "CoreMinimal.h"
#include "ProjectBrowser/Data/FProjectBrowserData.h"

// The launcher's window: a sidebar with the pages and the toolchain card; the Projects page with the list, the
// selected project's details and the build output; the New Project form; and the Templates page. It only draws,
// and hands every click and edit to the FProjectBrowser library
class SProjectBrowser final
{
public: // Functions
    SProjectBrowser() = delete;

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

    /** The row of the project at Index of the list: its tile, name, folder, status and when it was opened */
    static void DrawProjectRow(FProjectBrowserData& Data, int32 Index);

    /** The selected project's id, version, startup scene and folder */
    static void DrawProjectProperties(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The build configuration's switch */
    static void DrawConfiguration(FProjectBrowserData& Data);

    /** The buttons that build, open and remove Project; false once it was removed */
    [[nodiscard]] static bool DrawProjectActions(FProjectBrowserData& Data, class MApplication& Application, const FProjectEntry& Project);

    /** A picture area for a project: a faint grid, a square in the project's color, and a note */
    static void DrawProjectPicture(const FProjectEntry& Project);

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

    /** The picture of Template between Min and Max of Canvas, cut to fit; without one, a little ground and a hero on it */
    static void DrawTemplatePicture(const class SUICanvas& Canvas, const FProjectBrowserData& Data, const FProjectTemplate& Template,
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
