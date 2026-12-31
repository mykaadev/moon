#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

class MAssetTypeRegistry;

// The types of asset that Assets owns, named as asset files write them
struct FAssetsAssetTypes final
{
public: // Functions
    FAssetsAssetTypes() = delete;

    /** Registers data, textures, meshes and materials in AssetTypes */
    static void Register(MAssetTypeRegistry& AssetTypes);

public: // Variables
    /** Authored values: .toml */
    static constexpr FName Data = FName("Data");

    /** Many assets in one file, such as every item of a game; each row has its own id */
    static constexpr FName DataTable = FName("DataTable");

    /** An image: .png */
    static constexpr FName Texture = FName("Texture");

    /** A 3D model with its materials: .gltf or .glb */
    static constexpr FName Mesh = FName("Mesh");

    /** How a surface looks: .material */
    static constexpr FName Material = FName("Material");
};
