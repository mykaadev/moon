#pragma once

#include "Core/CoreMinimal.h"
#include "Launcher/ProjectBrowser/Types/FProjectBrowserData.h"

// The project browser's work: recent projects, new projects and the opening build
class LProjectBrowserLibrary final
{
public: // Functions
    LProjectBrowserLibrary() = delete;

    /** Reads the settings, fills the project list, finds templates and opens ProjectFile */
    static void Start(FProjectBrowserData& Data, FStringView EngineDirectory, FStringView SettingsPath, FStringView ProjectFile);

    /** Takes what the dialogs chose and follows the build, Settings naming the code editor; true when the project's program started */
    [[nodiscard]] static bool Update(FProjectBrowserData& Data, const class MSettingRegistry& Settings);

    /** Hands over the messages waiting to be shown, and forgets them */
    [[nodiscard]] static TArray<FBrowserNotice> TakeNotices(FProjectBrowserData& Data);

    /** Shows a page; the templates are found again on the pages that show them */
    static void SetView(FProjectBrowserData& Data, EBrowserView View);

    /** Selects the project at Index */
    static void SelectProject(FProjectBrowserData& Data, int32 Index);

    /** Loads the icon of each project and the picture of each template, once for each file */
    static void LoadPictures(FProjectBrowserData& Data, class MRenderer& Renderer);

    /** Selects the template at Index */
    static void SelectTemplate(FProjectBrowserData& Data, int32 Index);

    /** Filters the project list by name */
    static void SetSearch(FProjectBrowserData& Data, FStringView Search);

    /** Sets the new project's name */
    static void SetNewProjectName(FProjectBrowserData& Data, FStringView Name);

    /** Sets the folder the new project goes in */
    static void SetNewProjectFolder(FProjectBrowserData& Data, FStringView Folder);

    /** Sets the new project's description */
    static void SetNewProjectDescription(FProjectBrowserData& Data, FStringView Description);

    /** True when the project matches the search */
    [[nodiscard]] static bool IsShown(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The index of the chosen build configuration */
    [[nodiscard]] static int32 GetConfiguration(const FProjectBrowserData& Data);

    /** Chooses the build configuration at Index, unless a build runs */
    static void SetConfiguration(FProjectBrowserData& Data, int32 Index);

    /** Starts the project's game, or its editor; a project with C++ is built first */
    static void OpenProject(FProjectBrowserData& Data, FStringView ProjectFile, EBuildTarget Target = EBuildTarget::Game);

    /** Asks for a .project file to open */
    static void OpenOther(FProjectBrowserData& Data, class MApplication& Application);

    /** Asks where the selected project's file went */
    static void LocateSelectedProject(FProjectBrowserData& Data, class MApplication& Application);

    /** Asks for the folder of a new project */
    static void BrowseNewProjectFolder(FProjectBrowserData& Data, class MApplication& Application);

    /** Stops the build, when one runs */
    static void CancelBuild(FProjectBrowserData& Data);

    /** Makes the project of the form from the chosen template, and lists it first */
    static void CreateProject(FProjectBrowserData& Data);

    /** Forgets the selected project; its files stay */
    static void RemoveSelectedProject(FProjectBrowserData& Data);

    /** Opens the selected project's folder in the system's file viewer */
    static void ShowSelectedInFolder(FProjectBrowserData& Data);

    /** Writes the selected project's solution, then opens it in the code editor */
    static void OpenSelectedCode(FProjectBrowserData& Data);

    /** Opens the engine's documentation in the system's viewer */
    static void OpenDocumentation(FProjectBrowserData& Data);

    /** True while a build runs */
    [[nodiscard]] static bool IsBuilding(const FProjectBrowserData& Data);

    /** True while the dialog that picks a project file is open */
    [[nodiscard]] static bool IsChoosingProject(const FProjectBrowserData& Data);

    /** True while the dialog that picks a folder is open */
    [[nodiscard]] static bool IsChoosingFolder(const FProjectBrowserData& Data);

    /** The selected project, or null */
    [[nodiscard]] static const FProjectEntry* GetSelectedProject(const FProjectBrowserData& Data);

    /** The project's state: missing, building, failed, built or not built */
    [[nodiscard]] static FProjectStatus GetStatus(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** Whether the form's name can become a project; the error says why not */
    [[nodiscard]] static TResult<void> ValidateNewProject(const FProjectBrowserData& Data);

    /** What built the launcher */
    [[nodiscard]] static TArray<FToolchainLine> GetToolchain();

    /** The icon of Project, as the UI draws it; 0 when it has none */
    [[nodiscard]] static uint64 GetIconId(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** A project tile's color, picked from the project's name */
    [[nodiscard]] static FColor GetTileColor(FStringView Name);

private: // Functions
    /** Lists the projects of the settings again, keeping the selection when it is still valid */
    static void RefreshProjects(FProjectBrowserData& Data);

    /** Loads the picture File, once; an empty File has none */
    static void LoadPicture(FProjectBrowserData& Data, class MRenderer& Renderer, const FString& File);

    /** Finds the template folders again */
    static void RefreshTemplates(FProjectBrowserData& Data);

    /** Adds the lines that the build finished since the last call to Output */
    static void TakeLogLines(FProjectBrowserData& Data);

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
