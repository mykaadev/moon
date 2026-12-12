#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetKinds;

// The kinds of asset that Assets owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FAssetsAssetKinds::Texture);
struct FAssetsAssetKinds final
{
public: // Functions
    FAssetsAssetKinds() = delete;

    /** Registers data, textures and meshes in Kinds */
    static void Register(MAssetKinds& Kinds);

public: // Variables
    /** Authored values: .toml */
    static constexpr FName Data{"Data"};

    /** An image: .png */
    static constexpr FName Texture{"Texture"};

    /** A 3D model with its materials: .gltf or .glb */
    static constexpr FName Mesh{"Mesh"};
};
