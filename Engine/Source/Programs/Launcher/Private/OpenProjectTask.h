#pragma once

#include "CoreMinimal.h"

// Builds a game project with the build script of the engine, then starts the game of the
// project when the build succeeds. Update advances it; call it each frame
class MOpenProjectTask final
{
public:
    /** Where the task is */
    enum class EState : uint8
    {
        Building,
        Launched,
        Failed,
        Canceled,
    };

public: // Functions
    /** Validates the project file and starts its build with the given configuration */
    [[nodiscard]] static TResult<TUniquePtr<MOpenProjectTask>> Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration);

    /** Stops tracking the build */
    ~MOpenProjectTask();

    MOpenProjectTask(const MOpenProjectTask&) = delete;
    MOpenProjectTask& operator=(const MOpenProjectTask&) = delete;

    /** Collects build output, and starts the game once the build has finished */
    void Update();

    /** Stops the build */
    void Cancel();

    /** Where the task is */
    [[nodiscard]] EState GetState() const { return State; }

    /** True while the build runs */
    [[nodiscard]] bool IsBuilding() const { return State == EState::Building; }

    /** Everything that the build printed, then a final line about the outcome */
    [[nodiscard]] const FString& GetLog() const { return Log; }

    /** One line that describes the current state */
    [[nodiscard]] const FString& GetStatus() const { return Status; }

    /** The root folder of the project */
    [[nodiscard]] const FString& GetProjectDirectory() const { return ProjectDirectory; }

private:
    /** Constructor */
    MOpenProjectTask();

    /** Adds Text to the log, and drops the oldest output beyond MaxLogLength */
    void AppendLog(FStringView Text);

    /** Starts the built game of the project */
    void LaunchGame();

private: // Variables
    /** Log size beyond which the oldest output is dropped, in bytes */
    static constexpr int32 MaxLogLength = 512 * 1024;

    /** The name of the project */
    FString ProjectName;

    /** The root folder of the project */
    FString ProjectDirectory;

    /** The build configuration */
    FString Configuration;

    /** The running build */
    TUniquePtr<class MProcess> BuildProcess;

    /** Where the task is */
    EState State = EState::Building;

    /** The build output */
    FString Log;

    /** One line that describes the current state */
    FString Status;
};
