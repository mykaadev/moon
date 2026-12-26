#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/PropertyMarkers.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// What the game needs from the content, in Content/Settings/Playground.asset
struct FPlaygroundGameSettings final
{
    /** The screen with the coins, the time and the hints */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget))
    FAssetId Hud;
};
