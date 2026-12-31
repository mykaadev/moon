#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/CoreMinimal.h"

// The moves of an asset file change, saved so a failure can be undone
class LAssetChangeFileLibrary final
{
public: // Functions
    LAssetChangeFileLibrary() = delete;

    /** Writes that Moves are being made in the project of ContentDirectory */
    [[nodiscard]] static TResult<void> Write(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves);

    /** Adds that Moves are being made to what Write wrote, which costs the same however many moves there are */
    [[nodiscard]] static TResult<void> Append(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves);

    /** The change is complete, so nothing has to be taken back */
    static TResult<void> Clear(FStringView ContentDirectory);

    /** Takes back the change written there and clears it; true when there was one */
    static TResult<bool> TakeBack(FStringView ContentDirectory);

    /** The folder of the deleted files, Saved/Deleted */
    [[nodiscard]] static FString GetDeletedDirectory(FStringView ContentDirectory);

    /** A free place in Saved/Deleted for the file or folder at Path, taken from Paths */
    [[nodiscard]] static FString TakeDeletedPath(FStringView ContentDirectory, FStringView Path, bool bFile, class MFreePaths& Paths);

private: // Functions
    /** Where the change is written */
    [[nodiscard]] static FString GetFile(FStringView ContentDirectory);

    /** Moves as one record of the file */
    [[nodiscard]] static FString MakeRecord(FStringView ContentDirectory, TArrayView<const FAssetMove> Moves);

    /** The moves that File holds, with whole paths */
    [[nodiscard]] static TResult<TArray<FAssetMove>> Read(FStringView File, FStringView Project);

    /** Takes back what was made of Move; something new goes to a path of Paths */
    [[nodiscard]] static TResult<void> TakeBackOne(const FAssetMove& Move, FStringView ContentDirectory, class MFreePaths& Paths);

    /** Moves the file or folder at From to To, when From is there and To is not */
    [[nodiscard]] static TResult<void> PutBack(FStringView From, FStringView To);

};
