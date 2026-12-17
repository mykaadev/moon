#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// A scene of the test bench: the feature it shows, from the folder that holds its own folder, and its name
//
//     FSandboxScene Scene("Shadows", "CutoutShadow", Entry.Id);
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
