#pragma once

#include "CommandPalette/Data/FPaletteData.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The palette (Ctrl K): one search over assets, commands, settings, panels and entities
class SCommandPalette final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Palette");

    /** A palette for InEditor */
    explicit SCommandPalette(class MEditor& InEditor);

    /** Opens the palette with the search Query */
    void Open(FStringView Query = {});

    /** Remembers an asset that was opened, for the recent ones */
    void NoteOpened(FAssetId Id);

    /** Draws the palette while it is open, each frame */
    void DrawOverlay() override;

private:
    /** Draws the search with its scope; what the keys did in it */
    [[nodiscard]] EUIFieldEvent DrawSearch();

    /** Draws the rows in a list that is as tall as they are, up to a limit; true when one was clicked */
    [[nodiscard]] bool DrawItems();

    /** Draws a row; true when it was clicked */
    [[nodiscard]] bool DrawItem(const FPaletteItem& Item, int32 Index);

    /** Draws a name with its matching letters in the accent color, from X to Right; where it ends */
    static float DrawName(const class SUICanvas& Canvas, const FPaletteItem& Item, float X, float Right, float Top);

    /** Runs the chosen row, then closes the palette and says what it did */
    void RunChosen();

private: // Constants
    /** The palette's width, in design pixels */
    static constexpr float Width = 600.0f;

    /** The height of a row */
    static constexpr float RowHeight = 24.0f;

    /** The most that the list is tall */
    static constexpr float MaxListHeight = 320.0f;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The palette's state */
    FPaletteData Data;
};
