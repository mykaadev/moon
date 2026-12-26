#pragma once

#include "Assets/Images/Types/FImageArea.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// What changed in an image made in code since its changes were last taken
struct FImageChange final
{
    /** The image */
    FAssetId Id;

    /** True when it is new, or has another size or sharpness, so what shows it must be made again */
    bool bNew = false;

    /** The pixels that changed, in an image that is not new */
    TArray<FImageArea> Areas;
};
