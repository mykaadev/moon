#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "Reflection/PropertyMarkers.h"

// What the game needs from the content, in Content/Settings/Playground.toml
struct FPlaygroundGameSettings final
{
    /** The screen with the coins, the time and the hints */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget))
    FAssetId Hud{};
};
