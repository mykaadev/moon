#pragma once

#include "CoreMinimal.h"
#include "Platform/MFileDialog.h"
#include "ProjectBrowser/Data/FLauncherSettings.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Data/FProjectTemplate.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"

// The page the launcher shows
enum class EBrowserView : uint8
{
    Projects,
    NewProject,
    Templates,
};

// One project in the list, as read from its .project file
struct FProjectEntry final
{
    /** The .project file */
    FString File;

    /** The folder that holds it */
    FString Directory;

    /** The project's name; the file's name while the file cannot be read */
    FString Name;

    /** One line about the project */
    FString Description;

    /** The project's id, as text */
    FString Id;

    /** The project's version */
    FString Version;

    /** When it was last opened, in seconds since 1970; 0 when never */
    int64 OpenedAt = 0;

    /** True when the project names a startup data asset */
    bool bHasStartupData = false;

    /** True when the .project file is still where the list says */
    bool bExists = false;
};

// A project's state as the list shows it: a word and its tone
struct FProjectStatus final
{
    FString Text;
    EUITone Tone = EUITone::Faint;
};

// A message for the person, shown as a notification
struct FBrowserNotice final
{
    EUINotify Kind = EUINotify::Info;
    FString Text;
};

// A line of the toolchain card: what built the launcher, and whether it is as it should be
struct FToolchainLine final
{
    FString Text;
    bool bGood = false;
};

// One line of the build output, with the tone it is shown in
struct FOutputLine final
{
    FString Text;
    EUITone Tone = EUITone::Muted;
};

// The Output panel's header and its lines
struct FOutputView final
{
    /** What the build is doing, in the State's tone */
    FString State = "Idle";
    EUITone StateTone = EUITone::Faint;

    /** How far it got, from 0 to 1, and the tone of the bar */
    float Progress = 0.0f;
    EUITone BarTone = EUITone::Accent;

    /** True while a build runs, so it can be canceled */
    bool bCanCancel = false;

    /** The log lines; or, without them, one note in its tone */
    TArray<FOutputLine> Lines;
};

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
