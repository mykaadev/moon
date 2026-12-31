#include "Assets/Types/FAssetsAssetTypes.h"

#include "Assets/Registries/MAssetTypeRegistry.h"

void FAssetsAssetTypes::Register(MAssetTypeRegistry& AssetTypes)
{
    FAssetTypeDesc TextureDesc;
    TextureDesc.Name = Texture;
    TextureDesc.Extensions = {"png"};
    TextureDesc.Icon = EUIIcon::Image;
    TextureDesc.Hue = EUIHue::Green;
    TextureDesc.Tone = EUITone::Ok;
    TextureDesc.Order = 2;
    AssetTypes.Register(TextureDesc);

    FAssetTypeDesc DataDesc;
    DataDesc.Name = Data;
    DataDesc.Extensions = {"toml"};
    DataDesc.bTextReferences = true;
    DataDesc.bInTables = true;
    DataDesc.Icon = EUIIcon::Braces;
    DataDesc.Hue = EUIHue::Amber;
    DataDesc.Tone = EUITone::Normal;
    DataDesc.Summary = "authored values";
    DataDesc.Order = 6;
    DataDesc.NewText = FStringView("");
    AssetTypes.Register(DataDesc);

    // Its rows are assets of their own, which name what they use themselves
    FAssetTypeDesc TableDesc;
    TableDesc.Name = DataTable;
    TableDesc.Label = "Data Table";
    TableDesc.Noun = "data table";
    TableDesc.Icon = EUIIcon::Grid;
    TableDesc.Hue = EUIHue::Amber;
    TableDesc.Tone = EUITone::Normal;
    TableDesc.Summary = "many data assets in one file";
    TableDesc.Order = 7;
    TableDesc.NewText = FStringView("");
    AssetTypes.Register(TableDesc);

    FAssetTypeDesc MeshDesc;
    MeshDesc.Name = Mesh;
    MeshDesc.Extensions = {"gltf", "glb"};
    MeshDesc.Icon = EUIIcon::Package;
    MeshDesc.Hue = EUIHue::Steel;
    MeshDesc.Tone = EUITone::Normal;
    MeshDesc.Summary = "a 3D model";
    MeshDesc.Order = 10;
    AssetTypes.Register(MeshDesc);

    FAssetTypeDesc MaterialDesc;
    MaterialDesc.Name = Material;
    MaterialDesc.Extensions = {"material"};
    MaterialDesc.bTextReferences = true;
    MaterialDesc.Icon = EUIIcon::Palette;
    MaterialDesc.Hue = EUIHue::Pink;
    MaterialDesc.Tone = EUITone::Accent;
    MaterialDesc.Summary = "how a surface looks";
    MaterialDesc.Order = 11;
    MaterialDesc.NewText = FStringView("[Material]\n");
    AssetTypes.Register(MaterialDesc);
}
