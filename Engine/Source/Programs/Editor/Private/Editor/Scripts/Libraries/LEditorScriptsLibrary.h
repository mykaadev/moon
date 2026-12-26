#pragma once

#include "Core/CoreMinimal.h"

// Runs command files, one console line a frame, and takes pictures of the window or a panel
class LEditorScriptsLibrary final
{
public: // Functions
    LEditorScriptsLibrary() = delete;

    /** Registers the script and capture commands through Tool */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Starts running the command file Path; fails while another file runs or Path cannot be read */
    static TResult<void> Start(class MEditor& Editor, FStringView Path, bool bExitWhenDone, FStringView ReportPath);

    /** Runs the next line once the commands before it ended and documents are loaded */
    static void Update(class MEditor& Editor);

    /** True while a command file runs */
    [[nodiscard]] static bool IsRunning(const class MEditor& Editor);

    /** The lines of a command file's text Text, trimmed, without blank or # lines */
    [[nodiscard]] static TArray<FString> ReadLines(FStringView Text);

    /** The report of a command file as one line of JSON */
    [[nodiscard]] static FString MakeReport(const struct FEditorScriptData& Data, FStringView Error);

private:
    /** Registers script.expect with its many inputs through Tool */
    static void RegisterExpect(class MEditorTool& Tool, class MEditor& Editor);

    /** Starts running file of Arguments, for script.run */
    static TResult<struct FCommandResult> RunFile(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Waits for the frames, seconds or tasks of Arguments, for script.wait */
    static TResult<struct FCommandResult> RunWait(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Presses key of Arguments and lets go, or only one of the two with down or up, for script.key */
    static TResult<struct FCommandResult> RunKey(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Checks that the import setting --path of --asset holds --value, for script.expect */
    static TResult<struct FCommandResult> ExpectImport(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Types text of Arguments through the window, for script.type */
    static TResult<struct FCommandResult> RunType(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Moves the mouse to at of Arguments and clicks as do says, for script.mouse */
    static TResult<struct FCommandResult> RunMouse(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Moves, clicks or turns the wheel at Place on the screen, as the rest of the arguments of script.mouse say */
    static TResult<struct FCommandResult> UseMouse(class MEditor& Editor, const class FCommandArguments& Arguments, FVector2 Place);

    /** Saves the picture that Arguments ask for, for capture.screenshot */
    static TResult<struct FCommandResult> RunScreenshot(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Gives the picture that Arguments ask for to the caller, for capture.picture */
    static TResult<struct FCommandResult> RunPicture(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** The command file of Editor, kept by its scripts tool */
    [[nodiscard]] static struct FEditorScriptData& GetData(const class MEditor& Editor);

    /** Fails unless the entity or menu item Arguments name is there, or with --missing is not */
    [[nodiscard]] static TResult<struct FCommandResult> Expect(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Expect, again in each frame until it is met or --within is over, for script.expect */
    [[nodiscard]] static TResult<struct FCommandResult> RunExpect(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Whether Held, the value of What, is as --value, or --above and --below, say */
    [[nodiscard]] static TResult<struct FCommandResult> CheckValue(FStringView What, const FString& Held, const class FCommandArguments& Arguments);

    /** The value of Path on Entity as files write it; one number of a list by .X, .Y, .Z or .W */
    [[nodiscard]] static TResult<FString> ReadValue(class MEditor& Editor, class FEntity Entity, const FString& Path);

    /** The items of the menu Name, such as a main window menu or a right-click menu */
    [[nodiscard]] static TResult<TArray<struct FMenuItem>> BuildMenu(class MEditor& Editor, FStringView Name);

    /** Where the stored picture Path is, relative to the command file's folder */
    [[nodiscard]] static FString FindReference(const class MEditor& Editor, FStringView Path);

    /** Saves the picture Request, and lists it in the report of the running command file */
    static TResult<struct FCommandResult> SavePicture(class MEditor& Editor, const struct FPictureRequest& Request);

    /** Reads Text, such as "0, 40, 640, 360", as the area of Request */
    [[nodiscard]] static TResult<void> ReadArea(const FString& Text, struct FPictureRequest& Request);

    /** Reads --panel and --area of Arguments */
    [[nodiscard]] static TResult<struct FPictureRequest> ReadPicture(const class FCommandArguments& Arguments);

    /** Reads the console's output since the last line started into the line's record */
    static void CloseLine(class MEditor& Editor);

    /** Prints what the file did, writes its report, and closes the editor when it should */
    static void Finish(class MEditor& Editor);

    /** Writes the report to the data's report path, when it has one, logging when it cannot */
    static void WriteReport(const struct FEditorScriptData& Data, FStringView Error);

    /** Where a picture goes when no file is given: the user's Screenshots folder */
    [[nodiscard]] static TResult<FString> MakePicturePath(const class MEditor& Editor);

    /** True once the wait of the next line, started on its first call, has lasted Seconds */
    [[nodiscard]] static bool HasWaited(struct FEditorScriptData& Data, double Seconds);
};
