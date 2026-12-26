#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector2.h"

// Which part of a drawn frame to save as a picture, and where
struct FPictureRequest final
{
    /** The PNG file to write */
    FString Path;

    /** The panel to save, or empty for the whole window */
    FString PanelId;

    /** The stored picture it must look like, or empty to compare it with none */
    FString Reference;

    /** The corner of the part to save, in pixels from the corner of the panel or window */
    FVector2 AreaPosition;

    /** The size of that part, in pixels; not set to save all of the panel or window */
    TOptional<FVector2> AreaSize;
};
