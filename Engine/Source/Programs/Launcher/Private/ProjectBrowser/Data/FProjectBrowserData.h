#pragma once

#include "CoreMinimal.h"
#include "Platform/MFileDialog.h"
#include "ProjectBrowser/Data/FLauncherSettings.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Data/FProjectTemplate.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"
#include "ProjectBrowser/ProjectBrowserTypes.h"

// Everything the project browser knows: the settings, the project list, the new-project form and the build
// that opens a project. The single source of truth of the launcher; only the FProjectBrowser library writes it
struct FProjectBrowserData final
{
    /** The engine's folder, and the settings file; an empty path keeps the settings in memory only */
    FString EngineDirectory;
    FString SettingsPath;

    /** What the launcher remembers between runs */
    FLauncherSettings Settings;

    /** The page shown */
    EBrowserView View = EBrowserView::Projects;

    /** The recent projects, most recent first, and the selected one */
    TArray<FProjectEntry> Projects;
    int32 SelectedProject = IndexNone;

    /** The text that filters the project list */
    FString Search;

    /** The templates a new project can start from, and the chosen one */
    TArray<FProjectTemplate> Templates;
    int32 SelectedTemplate = 0;

    /** The new-project form */
    FString NewProjectName = "MyGame";
    FString NewProjectFolder;
    FString NewProjectDescription;

    /** The dialogs that pick a .project file and a folder */
    MFileDialog OpenProjectDialog;
    MFileDialog ChooseFolderDialog;

    /** The build that opens a project, while it runs and after */
    TUniquePtr<MProjectBuildTask> OpenTask;

    /** The folder of the project whose last build failed */
    FString FailedProjectDirectory;

    /** The missing .project file that the open dialog is finding again */
    FString LocatingProjectFile;

    /** A note shown in Output in place of a build log */
    FString OutputNote;

    /** The build log split into lines, and how long the log was when it was split */
    TArray<FString> LogLines;
    int32 LogLength = 0;

    /** Messages waiting to be shown */
    TArray<FBrowserNotice> Notices;
};
