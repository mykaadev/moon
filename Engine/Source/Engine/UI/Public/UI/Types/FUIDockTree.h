#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// The dock nodes of a built layout, and the tabs the layout names that no panel has
struct FUIDockTree final
{
    /** The number of dock positions, Floating being the last */
    static constexpr int32 DockCount = static_cast<int32>(EUIDock::Floating) + 1;

    /** The dock node of each dock position, or 0 */
    TStaticArray<uint32, DockCount> Nodes;

    /** Panel ids that the layout names but no panel has, by dock node */
    TMap<uint32, TArray<FString>> UnknownTabs;
};
