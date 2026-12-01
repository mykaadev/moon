#pragma once

#include "CoreMinimal.h"

enum class EUITone : uint8;

// The command palette (Ctrl K): a search over every command by title, id and category, the
// matching commands on the left, and the chosen one on the right with its description, its
// inputs as a schema and the same command for the console. The inputs field takes the
// --name=value arguments; Run, Enter or a double click runs the command, which lands in
// History when it changes the world
//
// Owner of:   the search, the chosen command and the typed inputs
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
    /** The commands that match the search, in the registry's order */
    [[nodiscard]] TArray<const struct FCommandDesc*> FindMatches() const;

    /** Draws the row of Command; true when it was clicked */
    [[nodiscard]] bool DrawRow(const struct FCommandDesc& Command, bool bChosen, bool& bRun);

    /** Draws the chosen command's details, Width pixels wide */
    void DrawDetails(const struct FCommandDesc& Command, float Width);

    /** Runs the chosen command with the typed inputs, and closes the palette */
    void RunChosen(const struct FCommandDesc& Command);

    /** The tone of a category's name */
    [[nodiscard]] static EUITone GetCategoryTone(FStringView Category);

    /** The inputs of Command as JSON, as tools read them */
    [[nodiscard]] static FString MakeSchema(const struct FCommandDesc& Command);

    /** The typed inputs to start with: each required input, waiting for its value */
    [[nodiscard]] static FString MakeInputTemplate(const struct FCommandDesc& Command);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** True when Draw must open the palette */
    bool bOpenNext = false;

    /** True in the first frame after it opened, when the search takes the keyboard */
    bool bFocusSearch = false;

    /** The search text */
    FString Query;

    /** The id of the chosen command */
    FString Chosen;

    /** The arguments typed for the chosen command */
    FString Inputs;

    /** The command that Inputs was made for */
    FString InputsFor;
};
