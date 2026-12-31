#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Scripts/Types/FEditorScriptData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's command files as a tool: it registers script and capture commands
class MScriptsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Scripts");

    /** The command files of InEditor */
    explicit MScriptsTool(class MEditor& InEditor);

    /** Runs the next line of the running file when it is ready */
    void Update() override;

    /** Starts running the command file Path; fails while another file runs or Path cannot be read */
    TResult<void> Start(FStringView Path, bool bExitWhenDone, FStringView ReportPath);

    /** True while a command file runs */
    [[nodiscard]] bool IsRunning() const;

    /** The lines of a command file's text Text, trimmed, without blank or # lines */
    [[nodiscard]] static TArray<FString> ReadLines(FStringView Text);

    /** The report of a command file as one line of JSON */
    [[nodiscard]] static FString MakeReport(const struct FEditorScriptData& Data, FStringView Error);

private: // Functions
    /** Registers the script and capture commands through Tool */
    void RegisterCommands();

    /** Registers script.expect with its many inputs through Tool */
    void RegisterExpect();

    /** Starts running file of Arguments, for script.run */
    TResult<struct FCommandResult> RunFile(const class FCommandArguments& Arguments);

    /** Waits for the frames, seconds or tasks of Arguments, for script.wait */
    TResult<struct FCommandResult> RunWait(const class FCommandArguments& Arguments);

    /** Presses key of Arguments and lets go, or only one of the two with down or up, for script.key */
    TResult<struct FCommandResult> RunKey(const class FCommandArguments& Arguments);

    /** Checks that the import setting --path of --asset holds --value, for script.expect */
    TResult<struct FCommandResult> ExpectImport(const class FCommandArguments& Arguments);

    /** Types text of Arguments through the window, for script.type */
    TResult<struct FCommandResult> RunType(const class FCommandArguments& Arguments);

    /** Finds the place on the screen that on, at and panel of Arguments name, and gives it to Use, for script.mouse and script.touch */
    TResult<struct FCommandResult> RunAt(const class FCommandArguments& Arguments, TFunction<TResult<struct FCommandResult>(FVector2)> Use);

    /** Puts a finger on Place on the screen, moves it there or takes it away, as the rest of the arguments of script.touch say */
    TResult<struct FCommandResult> UseFinger(const class FCommandArguments& Arguments, FVector2 Place);

    /** Moves, clicks or turns the wheel at Place on the screen, as the rest of the arguments of script.mouse say */
    TResult<struct FCommandResult> UseMouse(const class FCommandArguments& Arguments, FVector2 Place);

    /** Saves the picture that Arguments ask for, for capture.screenshot */
    TResult<struct FCommandResult> RunScreenshot(const class FCommandArguments& Arguments);

    /** Gives the picture that Arguments ask for to the caller, for capture.picture */
    TResult<struct FCommandResult> RunPicture(const class FCommandArguments& Arguments);

    /** Fails unless the entity or menu item Arguments name is there, or with --missing is not */
    [[nodiscard]] TResult<struct FCommandResult> Expect(const class FCommandArguments& Arguments);

    /** Expect, again in each frame until it is met or --within is over, for script.expect */
    [[nodiscard]] TResult<struct FCommandResult> RunExpect(const class FCommandArguments& Arguments);

    /** Whether Held, the value of What, is as --value, or --above and --below, say */
    [[nodiscard]] static TResult<struct FCommandResult> CheckValue(FStringView What, const FString& Held, const class FCommandArguments& Arguments);

    /** The value of Path on Entity as files write it; one number of a list by .X, .Y, .Z or .W */
    [[nodiscard]] TResult<FString> ReadValue(class FEntity Entity, const FString& Path);

    /** The items of the menu Name, such as a main window menu or a right-click menu */
    [[nodiscard]] TResult<TArray<struct FMenuItem>> BuildMenu(FStringView Name);

    /** Where the stored picture Path is, relative to the command file's folder */
    [[nodiscard]] FString FindReference(FStringView Path) const;

    /** Saves the picture Request, and lists it in the report of the running command file */
    TResult<struct FCommandResult> SavePicture(const struct FPictureRequest& Request);

    /** Reads Text, such as "0, 40, 640, 360", as the area of Request */
    [[nodiscard]] static TResult<void> ReadArea(const FString& Text, struct FPictureRequest& Request);

    /** Reads --panel and --area of Arguments */
    [[nodiscard]] static TResult<struct FPictureRequest> ReadPicture(const class FCommandArguments& Arguments);

    /** Reads the console's output since the last line started into the line's record */
    void CloseLine();

    /** Prints what the file did, writes its report, and closes the editor when it should */
    void Finish();

    /** Writes the report to the data's report path, when it has one, logging when it cannot */
    static void WriteReport(const struct FEditorScriptData& Data, FStringView Error);

    /** Where a picture goes when no file is given: the user's Screenshots folder */
    [[nodiscard]] TResult<FString> MakePicturePath() const;

    /** True once the wait of the next line, started on its first call, has lasted Seconds */
    [[nodiscard]] static bool HasWaited(struct FEditorScriptData& Data, double Seconds);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The command file that runs */
    FEditorScriptData Data;
};
