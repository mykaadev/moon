#pragma once

#include "Core/CoreMinimal.h"

// The state of the column beside an open asset
struct FAssetFieldsData final
{
    /** The text the column is filtered by */
    FString Search;

    /** The sections that are folded shut, by name */
    TArray<FString> Folded;

    /** True when the asset cannot change, such as one of a module */
    bool bReadOnly = false;
};
