#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// A scene of the test bench: the feature it shows, from the folder that holds its own folder, and its name
struct FSandboxScene final
{
    /** The feature the scene shows, such as Shadows */
    FString Feature;

    /** The scene's name, such as CutoutShadow */
    FString Name;

    /** The scene asset */
    FAssetId Id;
};
