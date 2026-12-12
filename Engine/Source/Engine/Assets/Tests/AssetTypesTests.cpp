#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetTypes.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"

#include <doctest/doctest.h>

TEST_CASE("Assets registers its types, found by name in any letter case and by extension")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MAssetTypes& AssetTypes = Registries->GetRegistry<MAssetTypes>();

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
    const FAssetTypeDesc Texture{.Name = FAssetsAssetTypes::Texture};
    CHECK(Texture.GetLabel() == "Texture");
    CHECK(Texture.GetNoun() == "texture");

    const FAssetTypeDesc Input{.Name = "InputActions", .Label = "Input", .Noun = "input actions"};
    CHECK(Input.GetLabel() == "Input");
    CHECK(Input.GetNoun() == "input actions");
}

TEST_CASE("AssetTypes list in their order, whatever order modules registered them in")
{
    MAssetTypes AssetTypes;
    AssetTypes.Register({.Name = "Late", .Extensions = {"late"}, .Order = 2});
    AssetTypes.Register({.Name = "Early", .Extensions = {"early"}, .Order = 1});
    const TArray<const FAssetTypeDesc*> Sorted = AssetTypes.GetSorted();
    REQUIRE(Sorted.Num() == 2);
    CHECK(Sorted[0]->Name.GetText() == "Early");
    CHECK(Sorted[1]->Name.GetText() == "Late");
}
