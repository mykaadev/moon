#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/PropertyMarkers.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// What the game needs from the content, in Content/Settings/Sandbox.asset
struct FSandboxGameSettings final
{
    /** The sticks and buttons for a player with a touch screen */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget))
    FAssetId TouchControls;
};
