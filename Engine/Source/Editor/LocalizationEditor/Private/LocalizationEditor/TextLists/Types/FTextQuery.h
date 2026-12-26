#pragma once

#include "Core/CoreMinimal.h"
#include "LocalizationEditor/TextLists/Types/TextListsTypes.h"

// What a list of texts shows
struct FTextQuery final
{
    /** The code of the language */
    FString Language;

    /** Only this category and those inside it; empty for all */
    FString Category;

    /** Only the texts in this state */
    ETextFilter Filter = ETextFilter::All;

    /** The words to look for in texts, translations and keys */
    FString Search;

    [[nodiscard]] bool operator==(const FTextQuery& Other) const = default;
};
