#pragma once

#include "CoreMinimal.h"
#include "CommandPalette/Data/PaletteData.h"
#include "UI/UIStyle.h"

// The command palette's library: the search over every command by title, id and category, the
// chosen command, the arguments typed for it, and running it
//
// Owner of:   nothing; the state is FPaletteData, which the caller keeps
// Writes:     the FPaletteData passed in; whatever the run command changes
// Reads:      the editor's commands
// Events:     none
// Uses:       the editor
// Saved:      nothing
class FPalette final
{
public: // Types
    /** What running a command gave: a message for people, and whether it failed */
    struct FRunResult
    {
        FString Message;
        bool bFailed = false;
    };

public: // Functions
    FPalette() = delete;

    /** Asks the palette to open in the next frame, with an empty search */
    static void RequestOpen(FPaletteData& Data) { Data.bOpenNext = true; }

    /** True once when the palette must open: the search and the choice start empty, and the search takes the keyboard */
    [[nodiscard]] static bool TakeOpenRequest(FPaletteData& Data);

    /** True once after the palette opened, so the search takes the keyboard */
    [[nodiscard]] static bool TakeFocus(FPaletteData& Data);

    /** The search text */
    [[nodiscard]] static const FString& GetQuery(const FPaletteData& Data) { return Data.Query; }

    /** Sets the search text */
    static void SetQuery(FPaletteData& Data, FStringView Text) { Data.Query = FString(Text); }

    /** The commands whose title, id or category holds every word of the search, in the registry's order */
    [[nodiscard]] static TArray<const struct FCommandDesc*> FindMatches(const FPaletteData& Data, class MEditor& Editor);

    /** The index of the chosen command in Matches, moved by Step (an arrow key's -1 or 1) and kept within them; the first when none is chosen */
    [[nodiscard]] static int32 Choose(FPaletteData& Data, TArrayView<const struct FCommandDesc* const> Matches, int32 Step);

    /** Chooses the command Id */
    static void Choose(FPaletteData& Data, FStringView Id) { Data.Chosen = FString(Id); }

    /** The arguments typed for Command: each required input waiting for its value, until something is typed */
    [[nodiscard]] static const FString& GetInputs(FPaletteData& Data, const struct FCommandDesc& Command);

    /** Keeps the arguments typed for the chosen command */
    static void SetInputs(FPaletteData& Data, FStringView Text) { Data.Inputs = FString(Text); }

    /** The console line that runs Command with the typed arguments */
    [[nodiscard]] static FString MakeLine(const FPaletteData& Data, const struct FCommandDesc& Command);

    /** The inputs of Command as JSON, as tools read them */
    [[nodiscard]] static FString MakeSchema(const struct FCommandDesc& Command);

    /** True when Command can run now */
    [[nodiscard]] static bool CanRun(class MEditor& Editor, const struct FCommandDesc& Command);

    /** Why Command cannot run now, for people, or empty when it can */
    [[nodiscard]] static FString GetUnavailableReason(class MEditor& Editor, const struct FCommandDesc& Command);

    /** Whether Command changes the document, as a badge says it: "undoable" in the Ok tone, or "no document change" */
    [[nodiscard]] static FStringView GetChangeLabel(const struct FCommandDesc& Command);
    [[nodiscard]] static EUITone GetChangeTone(const struct FCommandDesc& Command);

    /** What running Command does, beside its Run button */
    [[nodiscard]] static FStringView GetRunNote(const struct FCommandDesc& Command);

    /** The tone of a category's name: Entity in the accent, Property and Component as prefab data, Play as a warning */
    [[nodiscard]] static EUITone GetCategoryTone(FStringView Category);

    /** Runs Command with the typed arguments; an input left waiting for its value counts as not given */
    [[nodiscard]] static FRunResult Run(const FPaletteData& Data, class MEditor& Editor, const struct FCommandDesc& Command);
};
