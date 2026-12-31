#pragma once

#include "Assets/Registries/MAssetRegistry.h"

// What a system made from assets, by their ids. When a file changes, the store forgets by itself what came from it, so the system makes
// it again the next time somebody asks. Keep a failure too, such as an unset optional, so a broken file is not read in each frame
template <typename ValueType>
class TAssetStore final
{
public: // Functions
    /** What is kept for Id; null when there is nothing, or when its file changed. It stays there until something is added or files change, which only happens between two frames */
    [[nodiscard]] const ValueType* Find(const MAssetRegistry& Assets, FAssetId Id)
    {
        if (SeenChanges != Assets.GetChangeCount())
        {
            for (const FAssetId Changed : Assets.GetChangedAssets(SeenChanges))
            {
                Values.Remove(Changed);
            }
            SeenChanges = Assets.GetChangeCount();
        }
        return Values.Find(Id);
    }

    /** Keeps Value for Id, in place of what was there. Ask Find first */
    const ValueType& Add(FAssetId Id, ValueType Value) { return Values.Add(Id, MoveTemp(Value)); }

private: // Variables
    /** What is kept */
    TMap<FAssetId, ValueType> Values;

    /** The changes that were looked at, as the registry counts them */
    uint64 SeenChanges = 0;
};
