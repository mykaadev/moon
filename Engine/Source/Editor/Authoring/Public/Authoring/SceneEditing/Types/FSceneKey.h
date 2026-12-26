#pragma once

#include "Core/CoreMinimal.h"

// What a view of an open document depends on; the view is made again when any of it changes
struct FSceneKey final
{
    /** The world's own number, so another document is never taken for this one */
    uint64 World = 0;

    /** The history's changes, which opening the document again counts too */
    uint64 Changes = 0;

    /** True while a change is being made: the world may then differ in every frame */
    bool bChanging = false;

    /** The times the document was written, after which other objects are unsaved */
    uint64 Saves = 0;

    /** The prefab library's reloads, which change the instances without the history */
    uint64 Reloads = 0;

    /** The registry's scans; an asset that is added, removed, moved or renamed makes one */
    uint64 Scans = 0;

    [[nodiscard]] bool operator==(const FSceneKey& Other) const = default;
};
