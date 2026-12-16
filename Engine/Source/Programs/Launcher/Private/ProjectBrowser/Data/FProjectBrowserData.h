#pragma once

#include "CoreMinimal.h"
#include "Platform/MFileDialog.h"
#include "ProjectBrowser/Data/FLauncherSettings.h"
#include "ProjectBrowser/ProjectBrowserTypes.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Data/FProjectTemplate.h"
#include "Rendering/MTexture.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"

// Everything the project browser knows: the settings, the project list, the new-project form and the build
// that opens a project. The single source of truth of the launcher; only the FProjectBrowser library writes it
struct FProjectBrowserData final
{
    /** The engine's folder */
    FString EngineDirectory;

    /** The settings file; an empty path keeps the settings in memory only */
    FString SettingsPath;

    /** What the launcher remembers between runs */
    FLauncherSettings Settings;

    /** The page shown */
    EBrowserView View = EBrowserView::Projects;

    /** The recent projects, most recent first */
    TArray<FProjectEntry> Projects;

    /** The selected project's index in Projects, or IndexNone */
    int32 SelectedProject = IndexNone;

    /** The text that filters the project list */
    FString Search;

    /** The templates a new project can start from */
    TArray<FProjectTemplate> Templates;

    /** The picture of each template that has one, by its file; null when the file cannot be read */
    TMap<FString, TUniquePtr<MTexture>> TemplatePictures;

    /** The chosen template's index in Templates */
    int32 SelectedTemplate = 0;

    /** The new project's name, as the form has it */
    FString NewProjectName = "MyGame";

    /** The folder the new project goes in */
    FString NewProjectFolder;

    /** The new project's one-line description */
    FString NewProjectDescription;

    /** The dialog that picks a .project file */
    MFileDialog OpenProjectDialog;

    /** The dialog that picks the new project's folder */
    MFileDialog ChooseFolderDialog;

    /** The build that opens a project, while it runs and after */
    TUniquePtr<MProjectBuildTask> OpenTask;

    /** The folder of the project whose last build failed */
    FString FailedProjectDirectory;

    /** The missing .project file that the open dialog is finding again */
    FString LocatingProjectFile;

    /** A note shown in Output in place of a build log */
    FString OutputNote;

    /** The build log split into lines */
    TArray<FString> LogLines;

    /** How long the log was when it was split */
    int32 LogLength = 0;

    /** Messages waiting to be shown */
    TArray<FBrowserNotice> Notices;
};
