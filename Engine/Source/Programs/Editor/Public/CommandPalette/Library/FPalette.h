#pragma once

#include "CommandPalette/Data/FPaletteData.h"
#include "CoreMinimal.h"

// The command palette's logic: search, the chosen command, its arguments and running it
class FPalette final
{
public: // Functions
    FPalette() = delete;

    /** Asks the palette to open in the next frame, with an empty search */
    static void RequestOpen(FPaletteData& Data) { Data.bOpenNext = true; }

    /** True once when the palette must open: search and choice start empty */
    [[nodiscard]] static bool TakeOpenRequest(FPaletteData& Data);

    /** True once after the palette opened, so the search takes the keyboard */
    [[nodiscard]] static bool TakeFocus(FPaletteData& Data);

    /** The search text */
    [[nodiscard]] static const FString& GetQuery(const FPaletteData& Data) { return Data.Query; }

    /** Sets the search text */
    static void SetQuery(FPaletteData& Data, FStringView Text) { Data.Query = FString(Text); }

    /** The commands whose title, id or category holds every word of the search */
    [[nodiscard]] static TArray<const struct FCommandDesc*> FindMatches(const FPaletteData& Data, class MEditor& Editor);

    /** The index of the chosen command in Matches, moved by Step (-1 or 1) and kept within them */
    [[nodiscard]] static int32 Choose(FPaletteData& Data, TArrayView<const struct FCommandDesc* const> Matches, int32 Step);

    /** Chooses the command Id */
    static void Choose(FPaletteData& Data, FStringView Id) { Data.Chosen = FString(Id); }

    /** The arguments typed for Command: each required input waiting for its value */
    [[nodiscard]] static const FString& GetInputs(FPaletteData& Data, const struct FCommandDesc& Command);

    /** Keeps the arguments typed for the chosen command */
    static void SetInputs(FPaletteData& Data, FStringView Text) { Data.Inputs = FString(Text); }

    /** True when Command can run now */
    [[nodiscard]] static bool CanRun(class MEditor& Editor, const struct FCommandDesc& Command);

    /** Why Command cannot run now, for people, or empty when it can */
    [[nodiscard]] static FString GetUnavailableReason(class MEditor& Editor, const struct FCommandDesc& Command);

    /** Runs Command with the typed arguments and gives its text */
    [[nodiscard]] static TResult<FString> Run(const FPaletteData& Data, class MEditor& Editor, const struct FCommandDesc& Command);
};
