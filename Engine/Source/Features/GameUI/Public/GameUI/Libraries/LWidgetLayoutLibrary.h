#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetStyleSet.h"
#include "GameUI/Types/GameUITypes.h"

// Where a box or a text goes in another box
class LWidgetLayoutLibrary final
{
public: // Functions
    LWidgetLayoutLibrary() = delete;

    /** Where a box of Size goes in Parent, kept to Anchor with Offset inward */
    [[nodiscard]] static FWidgetRect Place(const FWidgetRect& Parent, EWidgetAnchor Anchor, FVector2 Offset, FVector2 Size);

    /** The part that A and B share; without a size when they share none */
    [[nodiscard]] static FWidgetRect GetShared(const FWidgetRect& A, const FWidgetRect& B);

    /** The style named Name in Styles, or a plain one when there is none */
    [[nodiscard]] static const FWidgetStyle& FindStyle(const FWidgetStyleSet& Styles, FStringView Name);

    /** How far right a text goes in a box with Room to spare, for Align */
    [[nodiscard]] static float GetAlignOffset(EWidgetAlign Align, float Room);
};
