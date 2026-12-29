#pragma once

#include "Core/CoreMinimal.h"

// A button of a screen, and for one in a list the item that it is in
struct FWidgetButton final
{
    /** An item of a list */
    struct FItem final
    {
        /** The name of the list widget */
        FString List;

        /** The place of the item in the list */
        int32 Index = IndexNone;
    };

    /** The item of the list widget List that the button is in, or of the nearest list when List is empty; IndexNone for none */
    [[nodiscard]] int32 GetItem(FStringView List = {}) const
    {
        const FItem* const Found = Items.FindByPredicate([List](const FItem& Item) { return List.IsEmpty() || Item.List == List; });
        return Found != nullptr ? Found->Index : IndexNone;
    }

    /** The name of the button; empty for none */
    FString Name;

    /** The items that it is in, the nearest list first */
    TArray<FItem> Items;
};
