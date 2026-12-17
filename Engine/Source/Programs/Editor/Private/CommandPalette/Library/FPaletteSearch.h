#pragma once

#include "CommandPalette/Data/FPaletteData.h"
#include "CoreMinimal.h"

// Finds the palette's rows: each source adds its matches, then the best come first
class FPaletteSearch final
{
public: // Functions
    /** A search for the text in Data */
    FPaletteSearch(const FPaletteData& InData, class MEditor& InEditor);

    /** The rows, best first */
    [[nodiscard]] TArray<FPaletteItem> Find();

    /** The sign in front of a search that limits it, or empty: > for commands, / for assets, @ for entities */
    [[nodiscard]] static FStringView GetSign(FStringView Query);

private:
    /** True when Name matches the words, with how well in OutRank and the matching letters in OutLit */
    [[nodiscard]] bool Matches(FStringView Name, int32& OutRank, TArray<int32>& OutLit) const;

    /** Adds Item when its name matches, or when bAlso, with Bonus on its rank */
    void Add(FPaletteItem Item, int32 Bonus = 0, bool bAlso = false);

    /** Adds the open documents and the recent assets, under their heads */
    void AddOpenAndRecent();

    /** Adds the assets */
    void AddAssets();

    /** The row of an asset */
    [[nodiscard]] FPaletteItem DescribeAsset(const struct FAssetEntry& Entry) const;

    /** Adds the commands */
    void AddCommands();

    /** Adds the settings and the sections of Settings */
    void AddSettings();

    /** Adds the panels that the Window menu lists */
    void AddPanels();

    /** Adds the entities of the shown world */
    void AddEntities();

    /** Adds the typed line when it names a command or a setting, then how it can go on */
    void AddLines();

private: // Variables
    /** The palette's state */
    const FPaletteData& Data;

    /** The editor */
    class MEditor& Editor;

    /** The sign in front of the search */
    FStringView Sign;

    /** The search in lowercase, without its sign */
    FString Text;

    /** Its words */
    TArray<FString> Words;

    /** The rows found so far */
    TArray<FPaletteItem> Items;

    /** The most rows that show */
    static constexpr int32 MaxItems = 60;
};
