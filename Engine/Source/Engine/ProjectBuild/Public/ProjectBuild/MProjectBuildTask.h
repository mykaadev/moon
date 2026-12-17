#pragma once

#include "CoreMinimal.h"
#include "ProjectBuild/ProjectBuildTypes.h"

// Builds a game project with the build script of the engine, then starts the game or the
// editor of the project when the build succeeds, or nothing. Before the game starts, the
// project's command-line tool gives new content files their .meta files, with the asset
// types of the project's own modules. A project without C++ has nothing to build: the engine's
// ready-made programs open it at once, and only a Shipping game is made for it. The Launcher opens projects with it, and the editor's
// Build & Run builds and starts the game. Update advances it; call it each frame
//
//     TResult<TUniquePtr<MProjectBuildTask>> Task = MProjectBuildTask::Create(EngineDirectory, ProjectFile, "Development", EBuildTarget::Game);
class MProjectBuildTask final
{
public: // Variables
    /** The build configurations, in menu order */
    static constexpr FStringView Configurations[] = {"Debug", "Development", "Shipping"};

public: // Functions
    /** The command line that builds the project in ProjectDirectory in Configuration with the engine in EngineDirectory. With GameTarget, only that target is built */
    [[nodiscard]] static TArray<FString> GetBuildArguments(FStringView EngineDirectory, FStringView ProjectDirectory, FStringView Configuration, FStringView GameTarget = {});

    /** The folder in ProjectDirectory where a shared game goes, as a folder and a zip */
    [[nodiscard]] static FString GetShareFolder(FStringView ProjectDirectory);

    /** Validates the project file and starts its build with the given configuration, unless the programs of the engine are ready for it; Target starts when it finishes. With bOnlyTheGame, only the game is built, so a running editor of the project is left alone */
    [[nodiscard]] static TResult<TUniquePtr<MProjectBuildTask>> Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, EBuildTarget Target, bool bOnlyTheGame = false);

    /** Stops tracking the build */
    ~MProjectBuildTask();

    MProjectBuildTask(const MProjectBuildTask&) = delete;
    MProjectBuildTask& operator=(const MProjectBuildTask&) = delete;

    /** Collects build output, and starts the game or the editor once the build has finished */
    void Update();

    /** Stops the build */
    void Cancel();

    /** Passes Arguments to the game or editor that starts after the build, such as -RestoreSession */
    void SetLaunchArguments(TArray<FString> Arguments) { LaunchArguments = MoveTemp(Arguments); }

    /** Where the task is */
    [[nodiscard]] EBuildState GetState() const { return State; }

    /** True while the build runs */
    [[nodiscard]] bool IsBuilding() const { return State == EBuildState::Building; }

    /** Everything that the build printed, then a final line about the outcome */
    [[nodiscard]] const FString& GetLog() const { return Log; }

    /** The whole lines added to the log since the last call, for programs that read the output as it comes; a line still being written waits for its end */
    [[nodiscard]] TArray<FString> TakeNewLines();

    /** How far the build got, from 0 to 1, from the build tool's newest "[step/steps]" line */
    [[nodiscard]] float GetProgress() const;

    /** The steps done and the steps in all, from the build tool's newest "[step/steps]" line */
    [[nodiscard]] FBuildSteps GetSteps() const;

    /**
     * The whole lines of Log after its first Taken characters, moving Taken past them; a last line with no line break yet
     * stays for a later call
     */
    [[nodiscard]] static TArray<FString> TakeWholeLines(const FString& Log, int32& Taken);

    /**
     * Drops the oldest text of Log beyond MaxLength, moving Taken with it; when untaken text is dropped, Taken moves past
     * the cut line, so the next lines taken are whole
     */
    static void TrimLog(FString& Log, int32& Taken, int32 MaxLength);

    /** One line that describes the current state */
    [[nodiscard]] const FString& GetStatus() const { return Status; }

    /** The root folder of the project */
    [[nodiscard]] const FString& GetProjectDirectory() const { return ProjectDirectory; }

    /** What the task does once the build finishes */
    [[nodiscard]] EBuildTarget GetTarget() const { return Target; }

    /** The build configuration */
    [[nodiscard]] const FString& GetConfiguration() const { return Configuration; }

private: // Functions
    /** Constructor */
    MProjectBuildTask();

    /** Adds Text to the log, and drops the oldest output beyond MaxLogLength */
    void AppendLog(FStringView Text);

    /** Runs the project's command-line tool, which imports the new content files, or starts the target when there is no such tool */
    void StartImport();

    /**
     * The command line of a program of the project: its game, its editor or its command-line tool, as Kind is empty,
     * "Editor" or "CLI"
     */
    [[nodiscard]] TArray<FString> GetProgram(FStringView Kind) const;

    /** Starts the built game or editor of the project */
    void LaunchTarget();

    /** Ends the task in NewState, with NewStatus as the status, the log's last line and a log message */
    void Finish(EBuildState NewState, FStringView NewStatus);

private: // Variables
    /** Log size beyond which the oldest output is dropped, in bytes */
    static constexpr int32 MaxLogLength = 512 * 1024;

    /** The name of the project */
    FString ProjectName;

    /** The root folder of the project */
    FString ProjectDirectory;

    /** The .project file that the ready-made programs of the engine open; empty when the project has its own programs */
    FString ReadyProjectFile;

    /** The engine's folder */
    FString EngineDirectory;

    /** The build configuration */
    FString Configuration;

    /** What the task does once the build finishes */
    EBuildTarget Target = EBuildTarget::Game;

    /** The arguments the started program gets after its path */
    TArray<FString> LaunchArguments;

    /** The running build; null when nothing needs one */
    TUniquePtr<class MProcess> BuildProcess;

    /** The running import after the build, before the game starts */
    TUniquePtr<class MProcess> ImportProcess;

    /** Where the task is */
    EBuildState State = EBuildState::Building;

    /** The build output */
    FString Log;

    /** How much of Log TakeNewLines has given */
    int32 TakenLength = 0;

    /** One line that describes the current state */
    FString Status;
};
