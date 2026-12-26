#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/TestsPanel/Types/FTestsData.h"

// Lists the tests of the game or the engine, runs them, and reads how they went
class LTestsLibrary final
{
public: // Functions
    LTestsLibrary() = delete;

    /** Registers the commands test.run and test.stop through Tool */
    static void RegisterCommands(class MEditorTool& Tool, FTestsData& Data, class MEditor& Editor);

    /** Asks the build tool for the tests of the game, or of the engine */
    static TResult<void> List(FTestsData& Data, class MEditor& Editor, bool bEngine);

    /** Builds what the tests of Pick need, and runs them */
    static TResult<void> Run(FTestsData& Data, class MEditor& Editor, ETestPick Pick);

    /** Stops the run; the tests that did not end are not run */
    static void Stop(FTestsData& Data);

    /** True while tests run or are listed */
    [[nodiscard]] static bool IsBusy(const FTestsData& Data);

    /** True when Test is shown with the search of Data */
    [[nodiscard]] static bool IsShown(const FTestsData& Data, const FTestEntry& Test);

    /** How many tests are in State */
    [[nodiscard]] static int32 Count(const FTestsData& Data, ETestState State);

    /** How many tests have a tick */
    [[nodiscard]] static int32 CountPicked(const FTestsData& Data);

    /** Gives every shown test of Group a tick, or takes it away */
    static void Pick(FTestsData& Data, FStringView Group, bool bPicked);

    /** What goes on, or how the last run went */
    [[nodiscard]] static FString Describe(const FTestsData& Data);

    /** The test whose details are shown, or null */
    [[nodiscard]] static const FTestEntry* GetSelected(const FTestsData& Data);

    /** True when Line of a test's output says that something is wrong */
    [[nodiscard]] static bool IsWrong(FStringView Line);

    /** The index of the line where the first error of Test starts, or 0 */
    [[nodiscard]] static int32 FindWrongLine(const FTestEntry& Test);

    /** The file to open for a failed test: the code it names, or the file it is made of; or empty */
    [[nodiscard]] static FString FindSource(const FTestEntry& Test, const class MEditor& Editor);

    /** The pictures of a failed picture test, loaded once each run */
    [[nodiscard]] static FTestPictures FindPictures(FTestsData& Data, const FTestEntry& Test, class MEditor& Editor);

    /** Reads one line of the build tool: a test of the list, how one went, or what it wrote */
    static void ReadLine(FTestsData& Data, FStringView Line);

private: // Functions
    /** A test named Name, with its group and its title */
    [[nodiscard]] static FTestEntry Make(FStringView Name);

    /** Starts the build tool with Arguments as the background task Name */
    static TResult<void> Start(FTestsData& Data, class MEditor& Editor, TArray<FString> Arguments, FStringView Name);

    /** Reads what the build tool wrote since the last frame; false once it ended */
    static bool Update(FTestsData& Data);

    /** The picture in File, loaded once; null when there is none */
    [[nodiscard]] static const class ATextureAsset* LoadPicture(FTestsData& Data, class MEditor& Editor, const FString& File);

private: // Variables
    /** How a line starts that names a test, as TestList.cs of the build tool writes it */
    static constexpr FStringView NamePrefix = "Test: ";

    /** What picture tests and editor scripts have in their names */
    static constexpr FStringView PicturePart = "Game.Golden.";
    static constexpr FStringView ScriptPart = "Editor.Script.";

    /** The most lines kept of what a failed test wrote */
    static constexpr int32 MaxOutput = 400;

    /** The most errors kept of a build */
    static constexpr int32 MaxErrors = 20;
};
