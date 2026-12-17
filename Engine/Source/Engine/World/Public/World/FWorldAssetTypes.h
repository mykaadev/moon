#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The names of the asset types the worlds own, as .meta files write them
struct FWorldAssetTypes final
{
public: // Functions
    FWorldAssetTypes() = delete;

    /** Registers scenes, prefabs and flipbooks in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** A scene: .scene, with its objects in the Objects folder beside it */
    static constexpr FName Scene = FName("Scene");

    /** A hierarchy of entities to place many times: .prefab */
    static constexpr FName Prefab = FName("Prefab");

    /** Frames of a sprite sheet shown one after another: .flipbook */
    static constexpr FName Flipbook = FName("Flipbook");
};
