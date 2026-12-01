#pragma once

#include "CoreMinimal.h"

// Builds a game project with the build script of the engine, then starts the game or the
// editor of the project when the build succeeds, or nothing. The Launcher opens projects
// with it, and the editor's Build & Run builds and starts the game. Update advances it; call
// it each frame
//
//     TResult<TUniquePtr<MProjectBuildTask>> Task = MProjectBuildTask::Create(EngineDirectory, ProjectFile, "Development", MProjectBuildTask::ETarget::Game);
class MProjectBuildTask final
{
public:
    /** Where the task is */
    enum class EState : uint8
    {
        Building,
        Succeeded, // Built, with nothing to start
        Launched,
        Failed,
        Canceled,
    };

public: // Functions
    /** What the task starts once the build finishes */
    enum class ETarget : uint8
    {
        None,   // nothing: only the build
        Game,   // <Project>, the game
        Editor, // <Project>Editor, the project's editor
    };

    /** Validates the project file and starts its build with the given configuration; Target starts when it finishes. With bOnlyTheGame, only the game is built, so a running editor of the project is left alone */
    [[nodiscard]] static TResult<TUniquePtr<MProjectBuildTask>> Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, ETarget Target, bool bOnlyTheGame = false);

    /** Stops tracking the build */
    ~MProjectBuildTask();

    MProjectBuildTask(const MProjectBuildTask&) = delete;
    MProjectBuildTask& operator=(const MProjectBuildTask&) = delete;

    /** Collects build output, and starts the game or the editor once the build has finished */
    void Update();

    /** Stops the build */
    void Cancel();

    /** Where the task is */
    [[nodiscard]] EState GetState() const { return State; }

    /** True while the build runs */
    [[nodiscard]] bool IsBuilding() const { return State == EState::Building; }

    /** Everything that the build printed, then a final line about the outcome */
    [[nodiscard]] const FString& GetLog() const { return Log; }

    /** What was added to the log since the last call, for programs that show the output as it comes */
    [[nodiscard]] FString TakeNewOutput();

    /** How far the build got, from 0 to 1, from the build tool's newest "[step/steps]" line */
    [[nodiscard]] float GetProgress() const;

    /** One line that describes the current state */
    [[nodiscard]] const FString& GetStatus() const { return Status; }

    /** The root folder of the project */
    [[nodiscard]] const FString& GetProjectDirectory() const { return ProjectDirectory; }

    /** What starts once the build finishes */
    [[nodiscard]] ETarget GetTarget() const { return Target; }

    /** The build configuration */
    [[nodiscard]] const FString& GetConfiguration() const { return Configuration; }

private:
    /** Constructor */
    MProjectBuildTask();

    /** Adds Text to the log, and drops the oldest output beyond MaxLogLength */
    void AppendLog(FStringView Text);

    /** Starts the built game or editor of the project */
    void LaunchTarget();

private: // Variables
    /** Log size beyond which the oldest output is dropped, in bytes */
    static constexpr int32 MaxLogLength = 512 * 1024;

    /** The name of the project */
    FString ProjectName;

    /** The root folder of the project */
    FString ProjectDirectory;

    /** The build configuration */
    FString Configuration;

    /** What starts once the build finishes */
    ETarget Target = ETarget::Game;

    /** The running build */
    TUniquePtr<class MProcess> BuildProcess;

    /** Where the task is */
    EState State = EState::Building;

    /** The build output */
    FString Log;

    /** How much of Log TakeNewOutput has given */
    int32 TakenLength = 0;

    /** One line that describes the current state */
    FString Status;
};
