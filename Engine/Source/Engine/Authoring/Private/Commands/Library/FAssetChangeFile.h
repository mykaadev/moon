#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "CoreMinimal.h"

// The moves of an asset file change, saved so a failure can be undone
class FAssetChangeFile final
{
public: // Functions
    FAssetChangeFile() = delete;

    /** Writes that Moves are being made in the project of ContentDirectory */
    [[nodiscard]] static TResult<void> Write(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves);

    /** The change is complete, so nothing has to be taken back */
    static TResult<void> Clear(FStringView ContentDirectory);

    /** Takes back the change written there and clears it; true when there was one */
    static TResult<bool> TakeBack(FStringView ContentDirectory);

    /** A path in Directory with Base and Extension that nothing uses, adding _2, _3 and so on */
    [[nodiscard]] static FString FindFreePath(FStringView Directory, FStringView Base, FStringView Extension);

    /** A free place in Saved/Deleted for the file or folder at Path */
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
