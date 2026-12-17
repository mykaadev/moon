#pragma once

#include "CoreMinimal.h"

// Command files: text files of console lines, one command a line, that the editor runs one line
// a frame, each once the open documents have loaded; and pictures of the window or a panel. A
// line fails when the console prints an error while it runs or during the waits it asks for
//
//     # Shots.commands
//     scene.open --scene=Scenes/Arena
//     entity.create --name=Rock
//     capture.screenshot --file=Saved/Rock.png --panel=Scene.Viewport
//
//     FEditorScripts::Start(Editor, "Shots.commands", false, "Saved/Shots.json");
class FEditorScripts final
{
public: // Functions
    FEditorScripts() = delete;

    /** Registers script.run, script.wait, script.key, script.type, script.drop, script.mouse, script.expect and capture.screenshot through Tool */
    static void RegisterCommands(class MEditorTool& Tool, class MEditor& Editor);

    /** Starts running the command file Path; with bExitWhenDone, the editor closes once it ran, with exit code 1 when
     *  a line failed. A ReportPath gets the report once it ran, or when it cannot start. Fails while another file
     *  runs or when Path cannot be read */
    static TResult<void> Start(class MEditor& Editor, FStringView Path, bool bExitWhenDone, FStringView ReportPath);

    /** Runs the next line once the last line's pictures are saved, its waits over and the open documents loaded;
     *  called once a frame, after the background tasks advanced */
    static void Update(class MEditor& Editor);

    /** True while a command file runs */
    [[nodiscard]] static bool IsRunning(const class MEditor& Editor);

    /** The lines of a command file's text Text, trimmed, without blank lines and lines that start with # */
    [[nodiscard]] static TArray<FString> ReadLines(FStringView Text);

    /** The report of a command file as one line of JSON: the file, whether every line succeeded, each line with what
     *  the console answered, the pictures saved, and Error when the file could not run at all
     *
     *      {"file":"Shots.commands","ok":true,"lines":[{"line":"entity.create","ok":true,"message":"..."}],
     *       "pictures":["Saved/Rock.png"],"error":null} */
    [[nodiscard]] static FString MakeReport(const struct FEditorScriptData& Data, FStringView Error);

private:
    /** Registers script.expect with its many inputs through Tool */
    static void RegisterExpect(class MEditorTool& Tool, class MEditor& Editor);

    /** Starts running file of Arguments, for script.run */
    static TResult<struct FCommandResult> RunFile(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** Makes the running file wait for frames or tasks of Arguments, for script.wait */
    static TResult<struct FCommandResult> RunWait(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** Presses key of Arguments and lets go, or only one of the two with down or up, for script.key */
    static TResult<struct FCommandResult> RunKey(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** Checks that the import setting --path of --asset holds --value, for script.expect */
    static TResult<struct FCommandResult> ExpectImport(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** Types text of Arguments through the window, for script.type */
    static TResult<struct FCommandResult> RunType(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** Moves the mouse to at of Arguments, over a panel when they name one, and clicks as do says, for script.mouse */
    static TResult<struct FCommandResult> RunMouse(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** Saves the picture that Arguments ask for, for capture.screenshot */
    static TResult<struct FCommandResult> RunScreenshot(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** The command file of Editor, kept by its scripts tool */
    [[nodiscard]] static struct FEditorScriptData& GetData(const class MEditor& Editor);

    /** Fails unless the entity or the menu item that Arguments name is there, or with --missing is not; with --moved, unless the playing entity stands elsewhere than in the scene */
    [[nodiscard]] static TResult<struct FCommandResult> Expect(class MEditor& Editor, const class MCommandArguments& Arguments);

    /** The items of the menu Name: one of the main window's, Details for its More menu, or the selection's right-click menu in the Outliner or the Viewport */
    [[nodiscard]] static TResult<TArray<struct FMenuItem>> BuildMenu(class MEditor& Editor, FStringView Name);

    /** Where the stored picture Path is: from the folder of the command file that asks for it, when one does and Path is relative */
    [[nodiscard]] static FString FindReference(const class MEditor& Editor, FStringView Path);

    /**
     * Saves a picture of the window, or of the panel PanelId, to Path, printing in the console whether it was saved and,
     * unless Reference is empty, whether it looks like that stored picture
     */
    static TResult<struct FCommandResult> SavePicture(class MEditor& Editor, FStringView Path, FStringView PanelId, FStringView Reference);

    /** Reads the console's output since the last line started into the line's record */
    static void CloseLine(class MEditor& Editor);

    /** Prints what the file did, writes its report, and closes the editor when it should */
    static void Finish(class MEditor& Editor);

    /** Writes the report to the data's report path, when it has one, logging when it cannot */
    static void WriteReport(const struct FEditorScriptData& Data, FStringView Error);

    /** Where a picture goes when no file is given: the user's Screenshots folder, named after the project, the time
     *  and the frame */
    [[nodiscard]] static TResult<FString> MakePicturePath(const class MEditor& Editor);

    /** True once the current wait, started on its first call, has lasted Seconds */
    [[nodiscard]] static bool HasWaited(struct FEditorScriptData& Data, int32 Seconds);
};
