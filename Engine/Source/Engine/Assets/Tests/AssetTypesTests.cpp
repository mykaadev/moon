#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"

#include <doctest/doctest.h>

TEST_CASE("Assets registers its types, found by name in any letter case and by extension")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MAssetTypeRegistry& AssetTypes = Registries->GetRegistry<MAssetTypeRegistry>();

    CHECK(FName("Mesh") == FName::FromRuntime("mesh"));
    const FAssetTypeDesc* const Mesh = AssetTypes.FindDesc(FName::FromRuntime("mesh"));
    REQUIRE(Mesh != nullptr);
    CHECK(Mesh->Name.GetText() == "Mesh");
    CHECK(AssetTypes.FindByExtension("GLB") == Mesh);
    CHECK(AssetTypes.FindByExtension("gltf") == Mesh);
    CHECK(AssetTypes.FindByExtension("png") == AssetTypes.FindDesc(FAssetsAssetTypes::Texture));
    CHECK(AssetTypes.FindByExtension("toml") == AssetTypes.FindDesc(FAssetsAssetTypes::Data));
    CHECK(AssetTypes.FindByExtension("txt") == nullptr);
}

TEST_CASE("A type's label and noun default to its name")
{
    FAssetTypeDesc Texture;
    Texture.Name = FAssetsAssetTypes::Texture;
    CHECK(Texture.GetLabel() == "Texture");
    CHECK(Texture.GetNoun() == "texture");

    FAssetTypeDesc Input;
    Input.Name = "InputActions";
    Input.Label = "Input";
    Input.Noun = "input actions";
    CHECK(Input.GetLabel() == "Input");
    CHECK(Input.GetNoun() == "input actions");
}

TEST_CASE("AssetTypes list in their order, whatever order modules registered them in")
{
    MAssetTypeRegistry AssetTypes;
    FAssetTypeDesc Late;
    Late.Name = "Late";
    Late.Extensions = {"late"};
    Late.Order = 2;
    AssetTypes.Register(Late);
    FAssetTypeDesc Early;
    Early.Name = "Early";
    Early.Extensions = {"early"};
    Early.Order = 1;
    AssetTypes.Register(Early);
    const TArray<const FAssetTypeDesc*> Sorted = AssetTypes.GetSorted();
    REQUIRE(Sorted.Num() == 2);
    CHECK(Sorted[0]->Name.GetText() == "Early");
    CHECK(Sorted[1]->Name.GetText() == "Late");
}
