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

private:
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

    /** A picture area for a project: a faint grid, a square in the project's color, and a note */
    static void DrawProjectPicture(const FProjectEntry& Project);

    /** The build output: the state, the progress and the log */
    static void DrawOutput(FProjectBrowserData& Data, FVector2 Size);

    /** The New Project page: the templates, the form and what it will make */
    static void DrawNewProjectView(FProjectBrowserData& Data, class MApplication& Application);

    /** The Templates page */
    static void DrawTemplatesView(FProjectBrowserData& Data);

    /** The template cards of the New Project page */
    static void DrawTemplateGrid(FProjectBrowserData& Data);

    /** A small template card; true when clicked */
    [[nodiscard]] static bool DrawTemplateCard(const FProjectTemplate& Template, bool bSelected, float Width);

    /** A large template card of the Templates page; true when its button is pressed */
    [[nodiscard]] static bool DrawTemplateDetails(const FProjectBrowserData& Data, const FProjectTemplate& Template, float Width);

    /** A template's picture: a little ground and a hero on it */
    static void DrawTemplatePicture(float Height);

private: // Variables
    /** Below this window width, the sidebar shows icons only */
    static constexpr float CompactSidebarBelowWidth = 760.0f;

    /** Below this width, the details sit under the list instead of beside it */
    static constexpr float StackedDetailsBelowWidth = 600.0f;

    /** The sidebar's width, wide and compact */
    static constexpr float SidebarWidth = 220.0f;
    static constexpr float CompactSidebarWidth = 48.0f;

    /** The width of the details beside the list */
    static constexpr float DetailsWidth = 320.0f;

    /** The height of the build output */
    static constexpr float OutputHeight = 210.0f;

    /** The width of the project search */
    static constexpr float SearchWidth = 240.0f;
};
