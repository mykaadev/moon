#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The names of the asset types the worlds own, as asset files write them
struct FWorldAssetTypes final
{
public: // Functions
    FWorldAssetTypes() = delete;

    /** Registers scenes, prefabs and flipbooks in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** A scene, with its objects in files of their own */
    static constexpr FName Scene = FName("Scene");

    /** A hierarchy of entities to place many times */
    static constexpr FName Prefab = FName("Prefab");

    /** Frames of a sprite sheet shown one after another: .flipbook */
    static constexpr FName Flipbook = FName("Flipbook");
};
