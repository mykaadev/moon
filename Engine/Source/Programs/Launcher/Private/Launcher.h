#pragma once

#include "Application/ApplicationClient.h"
#include "CoreMinimal.h"
#include "LauncherSettings.h"
#include "OpenProjectTask.h"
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

    /** Draws the sidebar: the engine, the navigation and the engine folder */
    void DrawSidebar(class MApplication& Application, bool bCompact);

    /** Draws the project list, the details of the selected project, and the build output */
    void DrawProjectsView(class MApplication& Application);

    /** Draws the striped project list */
    void DrawProjectList(FVector2 Size);

    /** Draws the details and the actions of the selected project */
    void DrawProjectDetails(FVector2 Size);

    /** Draws the build state and the build log */
    void DrawOutput(FVector2 Size);

    /** Draws the new-project form */
    void DrawNewProjectView(class MApplication& Application);

    /** Draws the available templates */
    void DrawTemplatesView();

    /** Builds the project of ProjectFile and starts its game */
    void OpenProject(FStringView ProjectFile);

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
    static constexpr float SidebarWidth = 196.0f;

    /** Width of the icon-only sidebar, in pixels before scaling */
    static constexpr float CompactSidebarWidth = 48.0f;

    /** Width of the details panel beside the list, in pixels before scaling */
    static constexpr float DetailsWidth = 330.0f;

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
    FString NewProjectName;

    /** Text of the folder field */
    FString NewProjectFolder;

    /** Text of the description field */
    FString NewProjectDescription;

    /** Dialog of the Open Other button */
    MFileDialog OpenProjectDialog;

    /** Dialog of the Browse button */
    MFileDialog ChooseFolderDialog;

    /** The current or last open-project task */
    TUniquePtr<MOpenProjectTask> OpenTask;

    /** The folder of the last project whose build failed, or empty */
    FString FailedProjectDirectory;

    /** The build log, split into lines */
    TArray<FString> LogLines;

    /** Length of the build log when it was last split, in bytes */
    int32 LogLength = 0;
};
