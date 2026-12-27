#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Packing/Types/FPackKey.h"

// A chunk of the game that is packed
struct FGameChunk final
{
    /** What it is called, and whether it is encrypted */
    FString Name;
    bool bEncrypted = false;

    /** Its assets, why each is in it, and how many of them it takes by name or folder */
    TArray<FAssetId> Assets;
    TArray<FString> Reasons;
    int32 Taken = 0;
};

// Puts the files of a game to share into packed files, one for each chunk
class LGamePacksLibrary final
{
public: // Functions
    LGamePacksLibrary() = delete;

    /** The commands chunk.list, which says what is in each chunk, and game.pack, which packs the folder of a game to share */
    static void Register(class MCommandRegistry& Commands, const struct FAuthoringCommandContext& Context);

    /** The chunks of the project of Context, the base game first, with every asset of Files. An error names what is wrong with one */
    [[nodiscard]] static TResult<TArray<FGameChunk>> FindChunks(const FAuthoringCommandContext& Context, const TSet<FAssetId>& Shipped);

    /** The key of the project in ProjectDirectory, made now when it has none */
    [[nodiscard]] static TResult<FPackKey> FindKey(FStringView ProjectDirectory);

    /** Where the key of a project is, from its folder. Nobody else gets it: it is left out of source control */
    static constexpr FStringView KeyFile = "Saved/PackKey.txt";

private: // Functions
    /** Packs the folder that Arguments name */
    [[nodiscard]] static TResult<struct FCommandResult> Pack(const class FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Lists the assets of the chunk that Arguments name, or how many each has */
    [[nodiscard]] static TResult<FCommandResult> List(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The ids that the text or the bytes of the file at Path name */
    [[nodiscard]] static TArray<FAssetId> FindIds(TArrayView<const uint8> Bytes);
};
