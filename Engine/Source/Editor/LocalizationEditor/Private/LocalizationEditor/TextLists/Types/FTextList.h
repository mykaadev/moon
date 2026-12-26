#pragma once

#include "Core/CoreMinimal.h"
#include "LocalizationEditor/TextLists/Types/FTextQuery.h"

// The list of texts that is shown. It is made again only when the query or the project changed, so a text that was just translated stays in it
struct FTextList final
{
    /** What it was made for */
    FTextQuery Query;

    /** The MTranslations::GetJoinCount and, for unused translations, the changes that it was made after */
    uint64 JoinCount = 0;
    uint64 EditCount = 0;

    /** The ids of the texts, in the order of their categories */
    TArray<FString> Ids;

    /** For unused translations: how many ids at the start of Ids nothing uses for sure, so that they can be removed */
    int32 RemovableCount = 0;
};
