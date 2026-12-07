#pragma once

#include "CoreMinimal.h"
#include "ProjectBrowser/Data/FProjectBrowserData.h"

// The project browser's work: the recent projects, new projects from templates, and the build that opens a project
class FProjectBrowser final
{
public: // Functions
    FProjectBrowser() = delete;

    /** The build configurations a project can be built in */
    static constexpr FStringView Configurations[] = {"Debug", "Development", "Shipping"};

    /** Reads the settings, fills the project list (with the projects next to the engine on a first run) and finds the templates */
    static void Start(FProjectBrowserData& Data, FStringView EngineDirectory, FStringView SettingsPath);

    /** Cancels a build that still runs */
    static void Stop(FProjectBrowserData& Data);

    /** Takes what the dialogs chose and follows the build. True when the project's program started and the launcher's work is done */
    [[nodiscard]] static bool Update(FProjectBrowserData& Data);

    /** Hands over the messages waiting to be shown, and forgets them */
    [[nodiscard]] static TArray<FBrowserNotice> TakeNotices(FProjectBrowserData& Data);

    /** Shows a page; the templates are found again on the pages that show them */
    static void SetView(FProjectBrowserData& Data, EBrowserView View);

    /** Selects a project, or a template */
    static void SelectProject(FProjectBrowserData& Data, int32 Index);
    static void SelectTemplate(FProjectBrowserData& Data, int32 Index);

    /** Filters the project list by name */
    static void SetSearch(FProjectBrowserData& Data, FStringView Search);

    /** Fills in the new-project form */
    static void SetNewProjectName(FProjectBrowserData& Data, FStringView Name);
    static void SetNewProjectFolder(FProjectBrowserData& Data, FStringView Folder);
    static void SetNewProjectDescription(FProjectBrowserData& Data, FStringView Description);

    /** True when the project matches the search */
    [[nodiscard]] static bool IsShown(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The index of the chosen build configuration, and chooses another */
    [[nodiscard]] static int32 GetConfiguration(const FProjectBrowserData& Data);
    static void SetConfiguration(FProjectBrowserData& Data, int32 Index);

    /** Builds the project and starts its game, or its editor */
    static void OpenProject(FProjectBrowserData& Data, FStringView ProjectFile, EBuildTarget Target = EBuildTarget::Game);

    /** Asks for a .project file to open */
    static void OpenOther(FProjectBrowserData& Data, class MApplication& Application);

    /** Asks where the selected project's file went */
    static void LocateSelectedProject(FProjectBrowserData& Data, class MApplication& Application);

    /** Asks for the folder of a new project */
    static void BrowseNewProjectFolder(FProjectBrowserData& Data, class MApplication& Application);

    /** Stops the build */
    static void CancelBuild(FProjectBrowserData& Data);

    /** Makes the project of the form from the chosen template, and lists it first */
    static void CreateProject(FProjectBrowserData& Data);

    /** Forgets the selected project; its files stay */
    static void RemoveSelectedProject(FProjectBrowserData& Data);

    /** Opens the selected project's folder, or the engine's documentation, in the system's viewer */
    static void ShowSelectedInFolder(FProjectBrowserData& Data);
    static void OpenDocumentation(FProjectBrowserData& Data);

    /** True while a build runs */
    [[nodiscard]] static bool IsBuilding(const FProjectBrowserData& Data);

    /** True while a file or folder dialog is open */
    [[nodiscard]] static bool IsChoosingProject(const FProjectBrowserData& Data);
    [[nodiscard]] static bool IsChoosingFolder(const FProjectBrowserData& Data);

    /** The selected project, or null */
    [[nodiscard]] static const FProjectEntry* GetSelectedProject(const FProjectBrowserData& Data);

    /** The project's state: missing, building, failed, built or not built */
    [[nodiscard]] static FProjectStatus GetStatus(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** Whether the form's name can become a project; the error says why not */
    [[nodiscard]] static TResult<void> ValidateNewProject(const FProjectBrowserData& Data);

private: // Functions
    /** Lists the projects of the settings again, keeping the selection when it is still valid */
    static void RefreshProjects(FProjectBrowserData& Data);

    /** Finds the template folders again */
    static void RefreshTemplates(FProjectBrowserData& Data);

    /** Splits the build log into lines when it grew */
    static void RefreshLogLines(FProjectBrowserData& Data);

    /** Adds every project in the Projects folder next to the engine */
    static void AddProjectsNextToEngine(FProjectBrowserData& Data);

    /** Takes what the dialogs chose */
    static void TakeDialogResults(FProjectBrowserData& Data);

    /** Writes the settings, unless they live in memory only */
    static void SaveSettings(FProjectBrowserData& Data);

    /** Logs a problem and shows it */
    static void ShowError(FProjectBrowserData& Data, FStringView Text);

    /** Where a new project goes when the form has no folder yet */
    [[nodiscard]] static FString GetDefaultNewProjectFolder(const FProjectBrowserData& Data);
};
