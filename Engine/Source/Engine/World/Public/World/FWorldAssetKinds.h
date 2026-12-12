#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetKinds;

// The kinds of asset that the worlds own: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FWorldAssetKinds::Scene);
struct FWorldAssetKinds final
{
public: // Functions
    FWorldAssetKinds() = delete;

    /** Registers scenes, prefabs and flipbooks in Kinds */
    static void Register(MAssetKinds& Kinds);

public: // Variables
    /** A scene: .scene, with its objects in the Objects folder beside it */
    static constexpr FName Scene{"Scene"};

    /** A hierarchy of entities to place many times: .prefab, with its objects in the Objects folder beside it */
    static constexpr FName Prefab{"Prefab"};

    /** Frames of a sprite sheet shown one after another: .flipbook */
    static constexpr FName Flipbook{"Flipbook"};
};
