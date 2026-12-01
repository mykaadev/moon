#pragma once

#include "Application/ApplicationClient.h"
#include "CoreMinimal.h"
#include "LauncherSettings.h"
#include "ProjectBuildTask.h"
#include "Platform/FileDialog.h"
#include "ProjectTemplate.h"
#include "UI/UIStyle.h"

// The project browser: lists recent projects, creates new ones from templates, and opens
// a project by building it and starting its game
//
// Owner of:   the launcher settings, the project list, the new-project form, the open-project task
// Writes:     OpenProject, CreateProject, RemoveSelectedProject, and the controls of the window
// Reads:      nothing outside the class
// Events:     none
// Uses:       Engine (application, dialogs, processes, shell), UI (widgets), Projects (descriptors, templates)
// Saved:      the launcher settings file, which this class owns
class MLauncher final : public MApplicationClient
{
public: // Functions
    /** Constructor. With an empty InSettingsPath, nothing is loaded or saved */
    MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath);

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;
    void OnUpdate(class MApplication& Application, float DeltaTime) override;
    void OnShutdown(class MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** The page that the main area shows */
    enum class EView : uint8
    {
        Projects,
        NewProject,
        Templates,
    };

    /** One project of the list, read from its .project file */
    struct FProjectEntry final
    {
        /** The .project file */
        FString File;

        /** The folder of the project */
        FString Directory;

        /** The project name, or the file name when the file cannot be read */
        FString Name;

        /** The description, or empty */
        FString Description;

        /** The project id as text, or empty when the file cannot be read */
        FString Id;

        /** The game's version, or empty */
        FString Version;

        /** When the launcher last opened or created it, in seconds since 1970, or 0 when unknown */
        int64 OpenedAt = 0;

        /** True when the project names startup data */
        bool bHasStartupData = false;

        /** True when the file exists */
        bool bExists = false;
    };

    /** What the list shows about a project */
    struct FProjectStatus final
    {
        /** The status text */
        FString Text;

        /** The color of the status */
        EUITone Tone = EUITone::Faint;
    };

    /** Draws the sidebar: the engine, the navigation and the toolchain */
    void DrawSidebar(class MApplication& Application, bool bCompact);

    /** Draws the toolchain card at the bottom of the sidebar: the compiler, CMake and ccache that built the launcher */
    void DrawToolchain();

    /** Draws the project list, the details of the selected project, and the build output */
    void DrawProjectsView(class MApplication& Application);

    /** Draws the project list: a picture, the name and folder, the status and when it was opened */
    void DrawProjectList(FVector2 Size);

    /** Draws the details and the actions of the selected project */
    void DrawProjectDetails(class MApplication& Application, FVector2 Size);

    /** Draws the picture area of the selected project: a placeholder until projects keep screenshots */
    static void DrawProjectPicture(const FProjectEntry& Project);

    /** Draws a template as a card with a picture, Width pixels wide; true when it is clicked */
    [[nodiscard]] static bool DrawTemplateCard(const FProjectTemplate& Template, bool bSelected, float Width);

    /** Draws the templates as cards in a grid; true when one is clicked, which becomes the selected template */
    bool DrawTemplateGrid();

    /** Draws a template as a card with a larger picture, its folder and "Use this template", Width pixels wide; true when the button is pressed */
    [[nodiscard]] bool DrawTemplateDetails(const FProjectTemplate& Template, float Width);

    /** Draws a template's picture, Height pixels tall before scaling, across the width */
    static void DrawTemplatePicture(float Height);

    /** Shows NewView, and reads the templates again when it shows them */
    void SetView(EView NewView);

    /** Reads the template folders */
    void RefreshTemplates();

    /** Draws the build state and the build log */
    void DrawOutput(FVector2 Size);

    /** Draws the new-project form */
    void DrawNewProjectView(class MApplication& Application);

    /** Draws the available templates, with their folders and how a template becomes a project */
    void DrawTemplatesView();

    /** Builds the project of ProjectFile and starts its game, or its editor when Target says so */
    void OpenProject(FStringView ProjectFile, MProjectBuildTask::ETarget Target = MProjectBuildTask::ETarget::Game);

    /** Creates a project from the selected template and the form values */
    void CreateProject();

    /** Forgets the selected project; its files stay */
    void RemoveSelectedProject();

    /** Adds the projects found in the Projects folder next to the engine to the recent list */
    void AddProjectsNextToEngine();

    /** Rebuilds the project list from the settings */
    void RefreshProjects();

    /** Splits the build log into lines when it has grown */
    void RefreshLogLines();

    /** Writes the settings file, when there is one */
    void SaveSettings();

    /** Applies the results of the file and folder dialogs */
    void TakeDialogResults();

    /** Shows an error notification and writes it to the log */
    static void ShowError(FStringView Text);

    /** Asks for the .project file of the selected project, whose folder is missing */
    void LocateSelectedProject(class MApplication& Application);

    /** Why the new-project form cannot create its project: a bad name, a duplicate, or a folder that exists; ok when it can */
    [[nodiscard]] TResult<void> ValidateNewProject() const;

    /** How far the build got, from 0 to 1, read from the build's "[step/steps]" lines */
    [[nodiscard]] float GetBuildProgress() const;

    /** When a project was opened, for people: "Today, 18:52", "Yesterday", "3 days ago", "3 weeks ago" */
    [[nodiscard]] static FString FormatOpenedTime(int64 OpenedAt);

    /** The time now, in seconds since 1970 */
    [[nodiscard]] static int64 GetUnixSeconds();

    /** The status of Project, for its badge */
    [[nodiscard]] FProjectStatus GetStatus(const FProjectEntry& Project) const;

    /** The command that builds and runs Project, as a person would type it */
    [[nodiscard]] FString GetBuildCommand(const FProjectEntry& Project) const;

    /** The command that creates the project of the form, as a person would type it */
    [[nodiscard]] FString GetCreateCommand() const;

    /** Path as seen from the folder that holds the engine, when it is inside that folder */
    [[nodiscard]] FString ShortenPath(FStringView Path) const;

    /** The folder that a new project goes in when the user has not chosen one */
    [[nodiscard]] FString GetDefaultNewProjectFolder() const;

    /** True while a project build runs */
    [[nodiscard]] bool IsBuilding() const;

    /** The selected project, or null */
    [[nodiscard]] const FProjectEntry* GetSelectedProject() const;

    /** The color of the placeholder picture of a project, the same for each name */
    [[nodiscard]] static FColor GetTileColor(FStringView Name);

    /** Up to two capital letters of Name, for its placeholder picture */
    [[nodiscard]] static FString GetInitials(FStringView Name);

private: // Variables
    /** Below this window width, in pixels before scaling, the sidebar shows icons only */
    static constexpr float CompactSidebarBelowWidth = 760.0f;

    /** Below this width of the main area, in pixels before scaling, the details go under the list */
    static constexpr float StackedDetailsBelowWidth = 600.0f;

    /** Width of the sidebar, in pixels before scaling */
    static constexpr float SidebarWidth = 220.0f;

    /** Width of the icon-only sidebar, in pixels before scaling */
    static constexpr float CompactSidebarWidth = 48.0f;

    /** Width of the details panel beside the list, in pixels before scaling */
    static constexpr float DetailsWidth = 320.0f;

    /** Height of the Output panel, in pixels before scaling */
    static constexpr float OutputHeight = 210.0f;

    /** Width of the search field, in pixels before scaling */
    static constexpr float SearchWidth = 240.0f;

    /** The build configurations, in the order of the configuration control */
    static constexpr FStringView Configurations[] = {"Debug", "Development", "Shipping"};

    /** The engine folder */
    FString EngineDirectory;

    /** The settings file, or empty when settings are not kept */
    FString SettingsPath;

    /** What the launcher remembers between runs */
    FLauncherSettings Settings;

    /** The page that the main area shows */
    EView View = EView::Projects;

    /** The project list, in the order of the settings */
    TArray<FProjectEntry> Projects;

    /** Index of the selected project, or IndexNone */
    int32 SelectedProject = IndexNone;

    /** Text of the project search field */
    FString Search;

    /** The available project templates */
    TArray<FProjectTemplate> Templates;

    /** Index of the selected template */
    int32 SelectedTemplate = 0;

    /** Text of the name field */
    FString NewProjectName = "MyGame";

    /** Text of the folder field */
    FString NewProjectFolder;

    /** Text of the description field */
    FString NewProjectDescription;

    /** Dialog of the Open Other button */
    MFileDialog OpenProjectDialog;

    /** Dialog of the Browse button */
    MFileDialog ChooseFolderDialog;

    /** The current or last open-project task */
    TUniquePtr<MProjectBuildTask> OpenTask;

    /** The folder of the last project whose build failed, or empty */
    FString FailedProjectDirectory;

    /** The .project file whose new place the Open dialog is asked for, or empty */
    FString LocatingProjectFile;

    /** A line that Output shows until the next build, such as "Created MyGame…" */
    FString OutputNote;

    /** The build log, split into lines */
    TArray<FString> LogLines;

    /** Length of the build log when it was last split, in bytes */
    int32 LogLength = 0;
};
