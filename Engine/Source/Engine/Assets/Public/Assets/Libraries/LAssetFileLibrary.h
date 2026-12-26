#pragma once

#include "Assets/Types/FAssetMeta.h"
#include "Core/CoreMinimal.h"

// One asset on disk: a readable head with its id, type and settings, then its data
class LAssetFileLibrary final
{
public: // Functions
    LAssetFileLibrary() = delete;

    /** Reads and validates the head of the asset file Path; a bad [Import] keeps defaults and adds to OutWarnings */
    [[nodiscard]] static TResult<FAssetMeta> LoadMeta(FStringView Path, TArray<FString>* OutWarnings = nullptr);

    /** The head of the asset file Path, or the defaults when unreadable */
    [[nodiscard]] static FAssetMeta LoadMetaOf(FStringView Path);

    /** Reads and validates a head from Text, the start of the file Path */
    [[nodiscard]] static TResult<FAssetMeta> ParseMeta(FStringView Text, FStringView Path, TArray<FString>* OutWarnings = nullptr);

    /** The data of the asset file Path */
    [[nodiscard]] static TResult<TArray<uint8>> LoadData(FStringView Path);

    /** The bytes a loader reads at Path: an asset file's data, or any other file whole */
    [[nodiscard]] static TResult<TArray<uint8>> ReadBytes(FStringView Path);

    /** The data of the asset file Path, as text */
    [[nodiscard]] static TResult<FString> LoadText(FStringView Path);

    /** The data part of Whole, the text of a whole asset file; all of it when it has no head */
    [[nodiscard]] static FStringView GetData(FStringView Whole);

    /** The line of Whole, counted from 1, on which its data starts */
    [[nodiscard]] static int32 GetDataLine(FStringView Whole);

    /** Writes the asset file Path with Meta and Data, and replaces it when it exists */
    static TResult<void> Save(FStringView Path, const FAssetMeta& Meta, FStringView Data);

    /** Writes Meta as the head of the asset file Path and keeps its data */
    static TResult<void> SaveMeta(FStringView Path, const FAssetMeta& Meta);

    /** The text of the head of the asset file Path, before the line that starts the data */
    [[nodiscard]] static TResult<FString> LoadHead(FStringView Path);

    /** Writes Head as the head text of the asset file Path and keeps its data */
    static TResult<void> SaveHead(FStringView Path, FStringView Head);

    /** Writes Data as the data of the asset file Path and keeps its head */
    static TResult<void> SaveData(FStringView Path, FStringView Data);

    /** Writes a new asset file of Type at Path with a new id, Data and the file it came from */
    static TResult<FAssetMeta> Create(FStringView Path, FStringView Type, FStringView Data, FStringView Source = FStringView());

    /** The text of a whole asset file with Meta and Data */
    [[nodiscard]] static FString MakeText(const FAssetMeta& Meta, FStringView Data);

    /** The head text of Meta, before the line that starts the data */
    [[nodiscard]] static FString WriteMeta(const FAssetMeta& Meta);

    /** The asset file in Directory with the asset Id, for tools without a registry; empty when none */
    [[nodiscard]] static FString FindFile(FStringView Directory, const FAssetId& Id);

    /** The import settings in Meta that its type has */
    [[nodiscard]] static FImportSettings FindImport(FAssetMeta& Meta);

    /** True when Path is an asset file */
    [[nodiscard]] static bool IsAssetPath(FStringView Path);

    /** The asset file named Name in Directory */
    [[nodiscard]] static FString GetPath(FStringView Directory, FStringView Name);

public: // Variables
    /** The extension of asset files, without the dot */
    static constexpr FStringView Extension = "asset";

    /** The line between the head and the data */
    static constexpr FStringView DataMark = "#~ data";

private: // Functions
    /** Adds Message to OutWarnings, when the caller asked for warnings */
    static void AddWarning(TArray<FString>* OutWarnings, FString Message);
};
