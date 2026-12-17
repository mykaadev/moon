#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// Equal cells on a picture, to cut it into pieces
struct MSTRUCT(DisplayName("Grid")) FSpriteGrid final
{
    /** The size of each cell, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("px"))
    FVector2 CellSize = FVector2(32.0f, 32.0f);

    /** The space between two cells, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("px"))
    FVector2 Spacing;

    /** Where the first cell starts, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("px"))
    FVector2 Offset;

    /** True to leave out the cells where nothing is drawn */
    MPROPERTY(EditAnywhere)
    bool bSkipEmpty = true;
};
