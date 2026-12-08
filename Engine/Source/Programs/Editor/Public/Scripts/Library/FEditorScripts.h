#pragma once

#include "CoreMinimal.h"

// Command files: text files of console lines, one command a line, that the editor runs one line
// a frame, each once the open documents have loaded; and pictures of the window or a panel. A
// line fails when the console answers it with an error
//
//     # Shots.commands
//     scene.open --scene=Scenes/Arena
//     entity.create --name=Rock
//     capture.screenshot --file=Saved/Rock.png --panel=Scene.Viewport
//
//     FEditorScripts::Start(Editor, "Shots.commands", false);
class FEditorScripts final
{
public: // Functions
    FEditorScripts() = delete;

    /** Registers script.run, script.wait and capture.screenshot */
    static void Register(class MEditor& Editor);

    /** Starts running the command file Path; with bExitWhenDone, the editor closes once it ran, with exit code 1 when
     *  a line failed. Fails while another file runs or when Path cannot be read */
    static TResult<void> Start(class MEditor& Editor, FStringView Path, bool bExitWhenDone);

    /** Runs the next line once the last line's frame was drawn, its pictures saved and the open documents loaded;
     *  called once a frame */
    static void Update(class MEditor& Editor);

    /** True while a command file runs */
    [[nodiscard]] static bool IsRunning(const class MEditor& Editor);

    /** The lines of a command file's text Text, trimmed, without blank lines and lines that start with # */
    [[nodiscard]] static TArray<FString> ReadLines(FStringView Text);

private:
    /** Saves a picture of the window, or of the panel PanelId, to Path, printing in the console whether it was saved */
    static TResult<struct FCommandResult> SavePicture(class MEditor& Editor, FStringView Path, FStringView PanelId);

    /** Reads the console's output since the last line started into the line's record */
    static void CloseLine(class MEditor& Editor);

    /** Prints what the file did, and closes the editor when it should */
    static void Finish(class MEditor& Editor);

    /** Where a picture goes when no file is given: the user's Screenshots folder, named after the project and the
     *  time */
    [[nodiscard]] static TResult<FString> MakePicturePath(const class MEditor& Editor);
};
