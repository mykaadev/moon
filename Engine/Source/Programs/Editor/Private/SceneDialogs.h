#pragma once

#include "CoreMinimal.h"

// The editor's scene dialogs: Open Scene, with a list of the project's scenes; Save Scene as,
// which asks for a name; and "Save changes before closing?", with Save All, Don't Save and
// Cancel, before a new scene, another scene or quitting would lose unsaved work. Each one ends
// in a scene command
//
// Owner of:   the dialog that is open, and what it waits to do
// Writes:     New, Open, Quit, ShowOpen, SaveAll, ShowSaveAs, Draw
// Reads:      nothing
// Events:     none
// Uses:       the editor's scene and commands, the UI layer
// Saved:      nothing
class SSceneDialogs final
{
public: // Functions
    /** The dialogs of InEditor */
    explicit SSceneDialogs(class MEditor& InEditor);

    /** Starts a new scene, after asking when the open one has unsaved changes */
    void New();

    /** Opens the scene Reference, such as "Scenes/Arena", after asking when the open one has unsaved changes */
    void Open(FStringView Reference);

    /** Quits the editor, after asking when the scene has unsaved changes */
    void Quit();

    /** Shows the Open Scene dialog */
    void ShowOpen();

    /** Saves the scene, or asks for a name when it has no file yet */
    void SaveAll();

    /** Shows the Save Scene as dialog */
    void ShowSaveAs();

    /** Draws the open dialog; call it every frame */
    void Draw();

private:
    /** Asks before the waiting action when the scene has unsaved changes, or runs it now */
    void AskOrRun();

    /** Runs the waiting action now, throwing unsaved changes away */
    void RunPending();

    /** Draws "Save changes before closing?" while it is open */
    void DrawSavePrompt();

private: // Types
    /** What waits for the answer to the question about unsaved changes */
    enum class EPending : uint8
    {
        None,
        New,
        Open,
        Quit,
    };

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What waits */
    EPending Pending = EPending::None;

    /** The scene that Open waits to open */
    FString PendingReference;

    /** The dialog to open in the next Draw, or empty */
    FString OpenNext;

    /** The name typed in Save Scene as */
    FString Name;

    /** The scene chosen in Open Scene */
    FString Chosen;
};
