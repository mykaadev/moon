#pragma once

#include "Application/ApplicationClient.h"
#include "CoreMinimal.h"
#include "LauncherSettings.h"
#include "OpenProjectTask.h"
#include "Platform/FileDialog.h"
#include "ProjectTemplate.h"

#include <imgui.h>

// The project browser: lists recent projects, creates new ones from templates, and opens
// a project by building it and starting its game
//
// Owner of:   the launcher settings, the recent project list, the open-project task
// Writes:     OpenProject, CreateProject, and the buttons of the window
// Reads:      nothing outside the class
// Events:     none
// Uses:       Engine (application, dialogs, processes), Projects (descriptors, templates)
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
    /** One entry of the project list */
    struct FRecentProject final
    {
        /** The .project file */
        FString File;

        /** The project name, or the file name when the file cannot be read */
        FString Name;

        /** True when the file exists */
        bool bExists = false;
    };

    /** Draws the whole launcher window */
    void DrawWindow(class MApplication& Application);

    /** Draws the project list and its buttons */
    void DrawProjectList(class MApplication& Application);

    /** Draws the new-project form */
    void DrawNewProject(class MApplication& Application);

    /** Draws the build configuration, the messages and the build log */
    void DrawOutput();

    /** Puts the next button on the current row when it fits before RowRight (a screen position), otherwise on a new row */
    static void SameLineIfFits(const char* NextButtonLabel, float RowRight);

    /** Builds the project of ProjectFile and starts its game */
    void OpenProject(FStringView ProjectFile);

    /** Creates a project from the selected template and the form values */
    void CreateProject();

    /** Adds the projects found in the Projects folder next to the engine to the recent list */
    void AddProjectsNextToEngine();

    /** Rebuilds the project list from the settings */
    void RefreshRecentProjects();

    /** Writes the settings file, when there is one */
    void SaveSettings();

    /** Applies the results of the file and folder dialogs */
    void TakeDialogResults();

    /** Shows Text in the output panel, and logs it when it is an error */
    void ShowMessage(FStringView Text, bool bIsError);

    /** The folder that a new project goes in when the user has not chosen one */
    [[nodiscard]] FString GetDefaultNewProjectFolder() const;

    /** True while a project build runs */
    [[nodiscard]] bool IsBuilding() const;

    /** Copies Text into a fixed text buffer for an ImGui text field, and cuts it when it is too long */
    template <int32 Size>
    static void CopyToBuffer(FStringView Text, TStaticArray<char, Size>& Buffer);

private: // Variables
    /** Below this window width the panels stack vertically, in pixels before display scaling */
    static constexpr float WideLayoutMinWidth = 760.0f;

    /** Text color of error messages */
    static constexpr ImVec4 ErrorColor{1.0f, 0.45f, 0.4f, 1.0f};

    /** Text color of success messages */
    static constexpr ImVec4 SuccessColor{0.55f, 0.85f, 0.55f, 1.0f};

    /** The engine folder */
    FString EngineDirectory;

    /** The settings file, or empty when settings are not kept */
    FString SettingsPath;

    /** What the launcher remembers between runs */
    FLauncherSettings Settings;

    /** The project list, in the order of the settings */
    TArray<FRecentProject> RecentProjects;

    /** Index of the selected project, or IndexNone */
    int32 SelectedProject = IndexNone;

    /** The available project templates */
    TArray<FProjectTemplate> Templates;

    /** Index of the selected template */
    int32 SelectedTemplate = 0;

    /** Text of the name field */
    TStaticArray<char, 64> NewProjectName;

    /** Text of the folder field */
    TStaticArray<char, 1024> NewProjectFolder;

    /** Dialog of the Open Other button */
    MFileDialog OpenProjectDialog;

    /** Dialog of the Browse button */
    MFileDialog ChooseFolderDialog;

    /** The current or last open-project task */
    TUniquePtr<MOpenProjectTask> OpenTask;

    /** Log length at the last scroll to the bottom, in bytes */
    int32 LastLogLength = 0;

    /** The message of the output panel */
    FString Message;

    /** True when Message is an error */
    bool bMessageIsError = false;
};
