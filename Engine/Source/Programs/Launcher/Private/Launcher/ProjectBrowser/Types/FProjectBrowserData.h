#pragma once

#include "Core/CoreMinimal.h"
#include "Launcher/ProjectBrowser/Types/FLauncherSettings.h"
#include "Launcher/ProjectBrowser/Types/ProjectBrowserTypes.h"
#include "Platform/Objects/MFileDialog.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Projects/Types/FProjectTemplate.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Types/UITypes.h"

// Everything the project browser knows; only the LProjectBrowserLibrary library writes it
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

    /** The icons of the projects and the pictures of the templates, by file; null when unreadable */
    TMap<FString, TUniquePtr<ATextureAsset>> Pictures;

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

    /** The project whose code opens once its solution is written; empty for any other build */
    FString CodeProjectFile;

    /** The folder of the project whose last build failed */
    FString FailedProjectDirectory;

    /** The missing .project file that the open dialog is finding again */
    FString LocatingProjectFile;

    /** The lines of Output: the build log, or a note while there is none */
    TArray<FOutputLine> OutputLines;

    /** The most lines that Output keeps */
    static constexpr int32 MaxOutputLines = 10000;

    /** Messages waiting to be shown */
    TArray<FBrowserNotice> Notices;
};
