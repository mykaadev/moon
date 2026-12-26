#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Builds/Types/FEditorBuildData.h"

// The editor's project builds: Build & Run Game builds and starts the game
class LEditorBuildsLibrary final
{
public: // Functions
    LEditorBuildsLibrary() = delete;

    /** Registers Build & Run Game, Build, Zip Project and Cancel Build with Tool */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Builds the game with the build configuration, then starts it when bRun */
    static TResult<void> Start(class MEditor& Editor, bool bRun);

    /** Saves everything, then makes the game's folder and zip; fails without a startup scene */
    static TResult<void> Share(class MEditor& Editor, bool bForce);

    /** The steps of the latest Zip Project, or all of them waiting */
    [[nodiscard]] static TArray<FShareStep> GetShareSteps(const class MEditor& Editor);

    /** The command that shows where to fix what stopped Zip Project; empty for none */
    [[nodiscard]] static const FString& GetShareFix(const class MEditor& Editor);

    /** Opens the folder of the shared game */
    static TResult<void> OpenShareFolder(const class MEditor& Editor);

    /** Builds the editor in Configuration; on success the new editor starts */
    static TResult<void> StartEditor(class MEditor& Editor, FStringView Configuration);

    /** Stops the running build */
    static void Cancel(class MEditor& Editor);

    /** True while a build runs */
    [[nodiscard]] static bool IsBuilding(const class MEditor& Editor);

    /** The configuration that Build and Build & Run Game use: Debug, Development or Shipping */
    [[nodiscard]] static FString GetConfiguration(const class MEditor& Editor);

    /** The latest build, running or ended, or null before the first one */
    [[nodiscard]] static const class MProjectBuildTask* GetTask(const class MEditor& Editor);

    /** The first error lines of the latest build */
    [[nodiscard]] static const TArray<FString>& GetErrors(const class MEditor& Editor);

    /** Sets the configuration that Build and Build & Run Game use, for this run and the next */
    static void SetConfiguration(class MEditor& Editor, FStringView Configuration);

    /** Logs the compiler's errors and warnings among Lines, keeping the first in Errors */
    static void ReadLines(TArray<FString>& Errors, TArrayView<const FString> Lines);

private:
    /** Saves everything and looks for what keeps the game from being shared */
    static TResult<void> CheckShare(class MEditor& Editor, bool bForce, FString& OutFix);

    /** Starts a build as Start does and says which, for build.run and build.build */
    static TResult<struct FCommandResult> StartFromCommand(class MEditor& Editor, bool bRun);

    /** The builds of Editor, kept by its builds tool */
    [[nodiscard]] static FEditorBuildData& GetData(const class MEditor& Editor);

    /** Makes Started the latest build and follows it in a background task named Text */
    static void Take(class MEditor& Editor, TUniquePtr<class MProjectBuildTask> Started, FString Text);

    /** Follows the running build: its lines go to the log, and its end to a notice */
    static void Update(class MEditor& Editor);

    /** Tells that the game is ready to share, with a button that opens its folder */
    static void NotifyShared(class MEditor& Editor);

    /** Tells how the build that just ended went, or ends this editor when the new one has started */
    static void Finish(class MEditor& Editor);

private: // Variables
    /** The log category of the builds */
    static constexpr FLogCategory LogBuild = FLogCategory("Build");

    /** How many error lines of a build are kept */
    static constexpr int32 MaxErrors = 20;
};
