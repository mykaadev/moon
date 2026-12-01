#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// Authored values read from a TOML data file: asset references, numbers, text and flags.
// Keys of nested tables are joined with dots
//
//     [Sprites]
//     Ship = "8cf913e2-72b4-4c3a-9218-093f128ead01"
//
//     TResult<FAssetId> Ship = Data.GetAssetId("Sprites.Ship");
//
// Every getter fails with a message that names the file and the key, so a typo in the data
// is easy to find
class MDataAsset final
{
public: // Functions
    /** Reads a data file */
    [[nodiscard]] static TResult<MDataAsset> Load(FStringView FilePath);

    /** The asset id stored as text at Key */
    [[nodiscard]] TResult<FAssetId> GetAssetId(FStringView Key) const;

    /** The text at Key */
    [[nodiscard]] TResult<FString> GetString(FStringView Key) const;

    /** The number at Key. Whole numbers are accepted too */
    [[nodiscard]] TResult<double> GetNumber(FStringView Key) const;

    /** The true or false value at Key */
    [[nodiscard]] TResult<bool> GetBool(FStringView Key) const;

    /** True when the file has a value at Key */
    [[nodiscard]] bool Contains(FStringView Key) const;

    /** The file that the values came from */
    [[nodiscard]] const FString& GetFilePath() const { return FilePath; }

private: // Variables
    /** The file that the values came from */
    FString FilePath;

    /** Text values, by dotted key */
    TMap<FString, FString> Strings;

    /** Number values, by dotted key */
    TMap<FString, double> Numbers;

    /** True or false values, by dotted key */
    TMap<FString, bool> Bools;
};
