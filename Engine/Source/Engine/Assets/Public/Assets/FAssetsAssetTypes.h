#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

class MAssetTypes;

// The types of asset that Assets owns: their names, as .meta files write them
//
//     const TArray<FAssetEntry> Found = Registry.GetEntries(FAssetsAssetTypes::Texture);
struct FAssetsAssetTypes final
{
public: // Functions
    FAssetsAssetTypes() = delete;

    /** Registers data, textures, meshes and materials in AssetTypes */
    static void Register(MAssetTypes& AssetTypes);

public: // Variables
    /** Authored values: .toml */
    static constexpr FName Data = FName("Data");

    /** An image: .png */
    static constexpr FName Texture = FName("Texture");

    /** A 3D model with its materials: .gltf or .glb */
    static constexpr FName Mesh = FName("Mesh");

    /** How a surface looks: .material */
    static constexpr FName Material = FName("Material");
};
