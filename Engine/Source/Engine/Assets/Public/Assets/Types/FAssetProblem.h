#pragma once

#include "Core/CoreMinimal.h"

// An asset file that a scan left out
struct FAssetProblem final
{
    /** The file */
    FString File;

    /** Why, a sentence that names the file */
    FString Message;
};
