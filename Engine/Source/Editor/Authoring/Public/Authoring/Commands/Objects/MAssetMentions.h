#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Which assets the files of each asset name, kept so that a search for users reads only the files that matter
class MAssetMentions final
{
public: // Functions
    /** False when the files of Holder are known to name none of Ids; true also when they were not read yet */
    [[nodiscard]] bool MayMention(FAssetId Holder, TArrayView<const FAssetId> Ids) const;

    /** Keeps the ids that Texts, all the texts of Holder's files, name */
    void Keep(FAssetId Holder, TArrayView<const FString> Texts);

    /** Forgets the assets whose files changed since the last call, as the last poll of Assets found them */
    void ForgetChanged(const class MAssetRegistry& Assets);

private: // Variables
    /** The ids that the files of each asset name */
    TMap<FAssetId, TArray<FAssetId>> Mentioned;

    /** The change count of the assets that Mentioned is right for */
    uint64 Changes = 0;
};
