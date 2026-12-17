#pragma once

#include "CommandPalette/Data/FPaletteData.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The command palette (Ctrl K): a search over every command, with details of the chosen one
class SCommandPalette final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Palette");

    /** A palette for InEditor */
    explicit SCommandPalette(class MEditor& InEditor);

    /** Opens the palette with an empty search */
    void Open();

    /** Draws the palette while it is open, each frame */
    void DrawOverlay() override;

private:
    /** Draws the search box that keeps the keyboard, Width pixels wide */
    void DrawSearch(float Width);

    /** Draws the matching commands in a panel of Size; true when one was double-clicked */
    [[nodiscard]] bool DrawMatches(
        TArrayView<const struct FCommandDesc* const> Matches, int32 ChosenIndex, bool bScrollToChosen, FVector2 Size);

    /** Draws the row of Command, the Index-th match; true when it was clicked */
    [[nodiscard]] bool DrawRow(const struct FCommandDesc& Command, int32 Index, bool bChosen, bool& bRun);

    /** Draws the chosen command's details, Width pixels wide */
    void DrawDetails(const struct FCommandDesc& Command, float Width);

    /** Closes the palette and runs the chosen command through the library */
    void RunChosen(const struct FCommandDesc& Command);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The palette's state */
    FPaletteData Data;
};
