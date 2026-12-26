#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"

struct FFoundTexts;

// A file that can hold texts for players, as it was when it was listed
struct FTextFile final
{
    /** The file */
    FString Path;

    /** Its change stamp; not set when it could not be opened, so that the next search tries again */
    TOptional<uint64> Stamp;

    /** What it holds; null until it is read */
    TSharedPtr<const FFoundTexts> Found;
};

// An asset or the code folder of a project, whose files can hold texts for players
struct FTextSource final
{
    /** The asset; its Id is invalid for the code folder, and for a file that the registry left out */
    FAssetEntry Asset;

    /** The type of the asset; null for the code folder and for a type that no module has */
    const FAssetTypeDesc* Type = nullptr;

    /** The folder of its entity files or of the code; empty for an asset that is one file */
    FString Directory;

    /** Its files */
    TArray<FTextFile> Files;

    /** Why its files cannot be read; empty when they can */
    FString Problem;
};

// A file that a search must read
struct FUnreadTextFile final
{
    /** Where it belongs */
    const FTextSource* Source = nullptr;

    /** The file */
    FTextFile* File = nullptr;
};
