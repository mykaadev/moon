#include "Assets/FAssetsAssetKinds.h"
#include "Assets/MAssetKinds.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"

#include <doctest/doctest.h>

TEST_CASE("Assets registers its kinds, found by name in any letter case and by extension")
{
    const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
    const MAssetKinds& Kinds = Registries->Get<MAssetKinds>();

    CHECK(FName("Mesh") == FName::FromRuntime("mesh"));
    const FAssetKindDesc* const Mesh = Kinds.Find(FName::FromRuntime("mesh"));
    REQUIRE(Mesh != nullptr);
    CHECK(Mesh->Name.GetText() == "Mesh");
    CHECK(Kinds.FindByExtension("GLB") == Mesh);
    CHECK(Kinds.FindByExtension("gltf") == Mesh);
    CHECK(Kinds.FindByExtension("png") == Kinds.Find(FAssetsAssetKinds::Texture));
    CHECK(Kinds.FindByExtension("toml") == Kinds.Find(FAssetsAssetKinds::Data));
    CHECK(Kinds.FindByExtension("txt") == nullptr);
}

TEST_CASE("A kind's label and noun default to its name")
{
    const FAssetKindDesc Texture{.Name = FAssetsAssetKinds::Texture};
    CHECK(Texture.GetLabel() == "Texture");
    CHECK(Texture.GetNoun() == "texture");

    const FAssetKindDesc Input{.Name = "InputActions", .Label = "Input", .Noun = "input actions"};
    CHECK(Input.GetLabel() == "Input");
    CHECK(Input.GetNoun() == "input actions");
}

TEST_CASE("Kinds list in their order, whatever order modules registered them in")
{
    MAssetKinds Kinds;
    Kinds.Register({.Name = "Late", .Extensions = {"late"}, .Order = 2});
    Kinds.Register({.Name = "Early", .Extensions = {"early"}, .Order = 1});
    const TArray<const FAssetKindDesc*> Sorted = Kinds.GetSorted();
    REQUIRE(Sorted.Num() == 2);
    CHECK(Sorted[0]->Name.GetText() == "Early");
    CHECK(Sorted[1]->Name.GetText() == "Late");
}
