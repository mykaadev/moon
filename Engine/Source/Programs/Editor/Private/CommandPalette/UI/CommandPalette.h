#pragma once

#include "CoreMinimal.h"
#include "CommandPalette/Data/PaletteData.h"

// The command palette (Ctrl K): a search over every command by title, id and category, the
// matching commands on the left, and the chosen one on the right with its description, its
// inputs as a schema and the same command for the console. The inputs field takes the
// --name=value arguments; Run, Enter or a double click runs the command, which lands in
// History when it changes the world
//
// It only draws; its state is FPaletteData, read and changed through the FPalette library
//
// Owner of:   the palette's state (through the library only)
// Writes:     Open, Draw
// Reads:      nothing
// Events:     none
// Uses:       the editor's commands, the UI layer
// Saved:      nothing
class SCommandPalette final
{
public: // Functions
    /** A palette for InEditor */
    explicit SCommandPalette(class MEditor& InEditor);

    /** Opens the palette with an empty search */
    void Open();

    /** Draws the palette while it is open; call it every frame */
    void Draw();

private:
    /** Draws the row of Command; true when it was clicked */
    [[nodiscard]] bool DrawRow(const struct FCommandDesc& Command, bool bChosen, bool& bRun);

    /** Draws the chosen command's details, Width pixels wide */
    void DrawDetails(const struct FCommandDesc& Command, float Width);

    /** Closes the palette and runs the chosen command through the library */
    void RunChosen(const struct FCommandDesc& Command);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The palette's state, which only the FPalette library reads and writes */
    FPaletteData Data;
};
