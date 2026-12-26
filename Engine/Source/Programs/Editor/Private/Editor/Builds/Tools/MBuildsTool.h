#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Builds/Types/FEditorBuildData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's project builds as a tool: it makes the build commands
class MBuildsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Builds");

    /** The builds of InEditor's project */
    explicit MBuildsTool(class MEditor& InEditor);

    /** Stops the running build, and drops its task */
    ~MBuildsTool() override;

    /** Builds the game with the build configuration, then starts it when bRun */
    TResult<void> Start(bool bRun);

    /** Saves everything, then makes the game's folder and zip; fails without a startup scene */
    TResult<void> Share(bool bForce);

    /** The steps of the latest Zip Project, or all of them waiting */
    [[nodiscard]] TArray<FShareStep> GetShareSteps() const;

    /** The command that shows where to fix what stopped Zip Project; empty for none */
    [[nodiscard]] const FString& GetShareFix() const;

    /** Opens the folder of the shared game */
    TResult<void> OpenShareFolder() const;

    /** Builds the editor in Configuration; on success the new editor starts */
    TResult<void> StartEditor(FStringView Configuration);

    /** Stops the running build */
    void Cancel();

    /** True while a build runs */
    [[nodiscard]] bool IsBuilding() const;

    /** The configuration that Build and Build & Run Game use: Debug, Development or Shipping */
    [[nodiscard]] FString GetConfiguration() const;

    /** The latest build, running or ended, or null before the first one */
    [[nodiscard]] const class MProjectBuildTask* GetTask() const;

    /** The first error lines of the latest build */
    [[nodiscard]] const TArray<FString>& GetErrors() const;

    /** Sets the configuration that Build and Build & Run Game use, for this run and the next */
    void SetConfiguration(FStringView Configuration);

    /** Logs the compiler's errors and warnings among Lines, keeping the first in Errors */
    static void ReadLines(TArray<FString>& Errors, TArrayView<const FString> Lines);

private: // Functions
    /** Registers Build & Run Game, Build, Zip Project and Cancel Build */
    void RegisterCommands();

    /** Saves everything and looks for what keeps the game from being shared */
    TResult<void> CheckShare(bool bForce, FString& OutFix);

    /** Starts a build as Start does and says which, for build.run and build.build */
    TResult<struct FCommandResult> StartFromCommand(bool bRun);

    /** Makes Started the latest build and follows it in a background task named Text */
    void Take(TUniquePtr<class MProjectBuildTask> Started, FString Text);

    /** Follows the running build: its lines go to the log, and its end to a notice */
    void FollowBuild();

    /** Tells that the game is ready to share, with a button that opens its folder */
    void NotifyShared();

    /** Tells how the build that just ended went, or ends this editor when the new one has started */
    void Finish();

private: // Variables
    /** The log category of the builds */
    static constexpr FLogCategory LogBuild = FLogCategory("Build");

    /** How many error lines of a build are kept */
    static constexpr int32 MaxErrors = 20;

    /** The editor */
    class MEditor& Editor;

    /** The latest build and its errors */
    FEditorBuildData Data;
};
