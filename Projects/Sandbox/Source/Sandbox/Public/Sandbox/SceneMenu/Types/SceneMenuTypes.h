#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A scene of the test bench: the feature it shows and its name
struct FSandboxScene final
{
    /** A scene without a name yet */
    FSandboxScene() = default;

    /** The scene InName that shows InFeature, whose asset is InId */
    FSandboxScene(FString InFeature, FString InName, FAssetId InId)
        : Feature(MoveTemp(InFeature))
        , Name(MoveTemp(InName))
        , Id(InId)
    {
    }

    /** The feature the scene shows, such as Shadows */
    FString Feature;

    /** The scene's name, such as CutoutShadow */
    FString Name;

    /** The scene asset */
    FAssetId Id;
};
