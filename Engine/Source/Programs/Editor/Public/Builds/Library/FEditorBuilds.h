#pragma once

#include "Builds/Data/FEditorBuildData.h"
#include "CoreMinimal.h"

// The editor's builds of its project: Build & Run builds the game and starts it, a restart
// with a build builds the editor itself. Each build runs as a background task that follows it
// each frame, logging the compiler's errors and warnings line by line
//
//     FEditorBuilds::Start(Editor, true);
class FEditorBuilds final
{
public: // Functions
    FEditorBuilds() = delete;

    /** Registers Build & Run, Build, Share Game and Cancel Build with Tool, which takes them along when it goes */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Builds the game with the build configuration, then starts it when bRun; the editor's own program is left alone */
    static TResult<void> Start(class MEditor& Editor, bool bRun);

    /**
     * Saves everything, then makes the folder and the zip of the game that a player gets. Fails without a startup scene, and
     * while the open scene has problems unless bForce
     */
    static TResult<void> Share(class MEditor& Editor, bool bForce);

    /** Builds the editor in Configuration; when the build succeeds, the new editor starts with -RestoreSession and this one ends */
    static TResult<void> StartEditor(class MEditor& Editor, FStringView Configuration);

    /** Stops the running build */
    static void Cancel(class MEditor& Editor);

    /** True while a build runs */
    [[nodiscard]] static bool IsBuilding(const class MEditor& Editor);

    /** The configuration that Build and Build & Run use: Debug, Development or Shipping */
    [[nodiscard]] static FString GetConfiguration(const class MEditor& Editor);

    /** The latest build, running or ended, or null before the first one */
    [[nodiscard]] static const class MProjectBuildTask* GetTask(const class MEditor& Editor);

    /** The first error lines of the latest build */
    [[nodiscard]] static const TArray<FString>& GetErrors(const class MEditor& Editor);

    /** Sets the configuration that Build and Build & Run use, for this run and the next */
    static void SetConfiguration(class MEditor& Editor, FStringView Configuration);

    /** Logs the compiler's errors and warnings among Lines of build output, keeping the first error lines in Errors */
    static void ReadLines(TArray<FString>& Errors, TArrayView<const FString> Lines);

private:
    /** Starts a build as Start does and says which, for build.run and build.build */
    static TResult<struct FCommandResult> StartFromCommand(class MEditor& Editor, bool bRun);

    /** The builds of Editor, kept by its builds tool */
    [[nodiscard]] static FEditorBuildData& GetData(const class MEditor& Editor);

    /** Makes Started the latest build, with no errors yet, and follows it in a background task named Text */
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
