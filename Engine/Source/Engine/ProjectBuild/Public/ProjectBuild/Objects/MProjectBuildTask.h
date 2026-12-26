#pragma once

#include "Core/CoreMinimal.h"
#include "ProjectBuild/Types/ProjectBuildTypes.h"

// Builds a game project, then starts its game or editor when the build succeeds
class MProjectBuildTask final
{
public: // Variables
    /** The build configurations, in menu order */
    static constexpr FStringView Configurations[] = {"Debug", "Development", "Shipping"};

public: // Functions
    /** The build command line for a project; GameTarget builds only that target */
    [[nodiscard]] static TArray<FString> GetBuildArguments(FStringView EngineDirectory, FStringView ProjectDirectory, FStringView Configuration, FStringView GameTarget = {});

    /** The folder in ProjectDirectory where a shared game goes, as a folder and a zip */
    [[nodiscard]] static FString GetShareFolder(FStringView ProjectDirectory);

    /** Validates the project file and starts its build; Target starts when it finishes */
    [[nodiscard]] static TResult<TUniquePtr<MProjectBuildTask>> Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, EBuildTarget Target, bool bOnlyTheGame = false);

    /** Runs the build tool with Arguments; Name says what it does in messages */
    [[nodiscard]] static TResult<TUniquePtr<MProjectBuildTask>> CreateTool(FStringView EngineDirectory, TArrayView<const FString> Arguments, FStringView Name);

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

    /** The whole log lines added since the last call; a half-written line waits */
    [[nodiscard]] TArray<FString> TakeNewLines();

    /** How far the build got, from 0 to 1, from the build tool's newest "[step/steps]" line */
    [[nodiscard]] float GetProgress() const;

    /** The steps done and the steps in all, from the build tool's newest "[step/steps]" line */
    [[nodiscard]] FBuildSteps GetSteps() const;

    /** The whole lines of Log after its first Taken characters; moves Taken past them */
    [[nodiscard]] static TArray<FString> TakeWholeLines(const FString& Log, int32& Taken);

    /** Drops the oldest Log text beyond MaxLength and moves Taken with it */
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

    /** Starts the build tool with the command line Arguments, and says NewStatus */
    TResult<void> StartBuild(TArray<FString> Arguments, FString NewStatus);

    /** Adds Text to the log, and drops the oldest output beyond MaxLogLength */
    void AppendLog(FStringView Text);

    /** Runs the project's command-line tool to import new content, else starts the target */
    void StartImport();

    /** The command line of the project's game, editor or command-line tool, by Kind */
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

    /** The .project file the ready-made programs open; empty when the project has its own */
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
