#pragma once

#include "CommandPalette/Data/FPaletteData.h"
#include "CoreMinimal.h"

// The palette's logic: one search over assets, commands, settings, panels and entities
class FPalette final
{
public: // Functions
    FPalette() = delete;

    /** Asks the palette to open in the next frame with the search Query */
    static void RequestOpen(FPaletteData& Data, FStringView Query = {});

    /** True once when the palette must open */
    [[nodiscard]] static bool TakeOpenRequest(FPaletteData& Data);

    /** True once when the search must take the keyboard */
    [[nodiscard]] static bool TakeFocus(FPaletteData& Data);

    /** The search text */
    [[nodiscard]] static const FString& GetQuery(const FPaletteData& Data) { return Data.Query; }

    /** Sets the search text; the first row is chosen again */
    static void SetQuery(FPaletteData& Data, FStringView Text);

    /** What the search looks through, such as "Commands" after a >; empty for everything */
    [[nodiscard]] static FString GetScope(const FPaletteData& Data, class MEditor& Editor);

    /** The rows of the search */
    [[nodiscard]] static const TArray<FPaletteItem>& GetItems(FPaletteData& Data, class MEditor& Editor);

    /** The index of the chosen row */
    [[nodiscard]] static int32 GetChosen(const FPaletteData& Data) { return Data.Chosen; }

    /** Chooses the row at Index */
    static void Choose(FPaletteData& Data, int32 Index) { Data.Chosen = Index; }

    /** True once after the arrow keys moved the choice, so its row scrolls into view */
    [[nodiscard]] static bool TakeMoved(FPaletteData& Data);

    /** Moves the choice with Up and Down, and gives the text that Tab, or Up in an empty search, puts in */
    [[nodiscard]] static TOptional<FString> OnKey(FPaletteData& Data, class MEditor& Editor, EUIFieldKey Key);

    /** Clears the search; true when it was empty, so the palette closes */
    [[nodiscard]] static bool GoBack(FPaletteData& Data);

    /** Runs the chosen row; false when it put text in the search, which then stays open */
    [[nodiscard]] static bool Run(FPaletteData& Data, class MEditor& Editor, TResult<FString>& OutMessage);

    /** Shows the chosen asset, or the chosen entity's, in the Content Browser; false when it has none */
    [[nodiscard]] static bool Browse(FPaletteData& Data, class MEditor& Editor);

    /** Puts an asset that was opened first in the recent ones, and keeps them for the next run */
    static void NoteOpened(FPaletteData& Data, class MEditor& Editor, FAssetId Id);

private:
    /** The command line that waits for the command's required values, or empty when it needs none */
    [[nodiscard]] static FString GetLineToFill(const struct FCommandDesc& Command);

    /** Runs a typed line as a command, or as the console does */
    [[nodiscard]] static TResult<FString> RunLine(FPaletteData& Data, class MEditor& Editor, const FString& Line);

    /** Runs a command or opens an asset by its command; its message, or its error */
    [[nodiscard]] static TResult<FString> RunCommand(class MEditor& Editor, FStringView Id, const class MCommandArguments& Arguments);

    /** Selects an entity and moves the view to it */
    [[nodiscard]] static TResult<FString> ShowEntity(class MEditor& Editor, FStringView Reference);

    /** Puts Text first in List, once, and keeps the first Most */
    static void PutFirst(TArray<FString>& List, const FString& Text, int32 Most);

    /** Reads the recent assets from the user's file, once */
    static void ReadRecent(FPaletteData& Data, class MEditor& Editor);

private: // Constants
    /** The folder of the files with the recent assets */
    static constexpr FStringView RecentFolder = "RecentAssets";

    /** The most recent assets kept */
    static constexpr int32 MaxRecent = 8;
};
