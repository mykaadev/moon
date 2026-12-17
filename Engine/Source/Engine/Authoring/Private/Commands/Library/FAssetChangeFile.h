#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "CoreMinimal.h"

// The moves of a change of asset files while it runs, in Saved/AssetChange.toml of the project. A change that fails, or
// that a crash cuts off, is taken back from it, so no file loses its .meta and with it its id
//
//     ENGINE_RETURN_IF_ERROR(FAssetChangeFile::TakeBack(Content));
//     ENGINE_RETURN_IF_ERROR(FAssetChangeFile::Write(Content, Moves));
//     ... make the moves ...
//     ENGINE_RETURN_IF_ERROR(FAssetChangeFile::Clear(Content));
class FAssetChangeFile final
{
public: // Functions
    FAssetChangeFile() = delete;

    /** Writes that Moves are being made in the project of ContentDirectory, in place of what was written before */
    [[nodiscard]] static TResult<void> Write(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves);

    /** The change is complete, so nothing has to be taken back */
    static TResult<void> Clear(FStringView ContentDirectory);

    /** Takes back what was made of the change that is written there, and clears it. Each file goes back only when it is
     *  not there, so it can run again after a failure. Does nothing without a change; true when there was one */
    static TResult<bool> TakeBack(FStringView ContentDirectory);

    /** A path in Directory named Base and Extension (with its dot, or empty) that no file or directory has: Base,
     *  then "Base_2", "Base_3"... with a number Base ends in counting on */
    [[nodiscard]] static FString FindFreePath(FStringView Directory, FStringView Base, FStringView Extension);

    /** A free place in Saved/Deleted for the file or folder at Path, under the path it has in the project's Content */
    [[nodiscard]] static FString FindDeletedPath(FStringView ContentDirectory, FStringView Path, bool bFile);

private: // Functions
    /** Where the change is written */
    [[nodiscard]] static FString GetFile(FStringView ContentDirectory);

    /** The moves that File holds, with whole paths */
    [[nodiscard]] static TResult<TArray<FAssetMove>> Read(FStringView File, FStringView Project);

    /** Takes back what was made of Move */
    [[nodiscard]] static TResult<void> TakeBackOne(const FAssetMove& Move, FStringView ContentDirectory);

    /** Moves the file or folder at From to To, when From is there and To is not */
    [[nodiscard]] static TResult<void> PutBack(FStringView From, FStringView To);

    /** Moves the file at From and its .meta to To, each when it is there and has no other in its place */
    [[nodiscard]] static TResult<void> PutBackWithMeta(FStringView From, FStringView To);
};
