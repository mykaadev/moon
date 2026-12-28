#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "AssetsTestHelpers.h"

/** Writes the material asset Name into Directory */
static FAssetId WriteMaterial(const MTemporaryDirectory& Directory, FStringView Name, FStringView Values, FAssetId Id = FAssetId::New())
{
    Directory.WriteAsset(FString::Format("{}.asset", Name), "Material", Id, FString::Format("[Material]\n{}", Values));
    return Id;
}

/** The registry of Directory's assets */
static TUniquePtr<MAssetRegistry> MakeRegistry(const MTemporaryDirectory& Directory)
{
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Directory.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    return Registry.StealValue();
}

TEST_CASE("A material takes from the one it is based on what it does not change")
{
    const MTemporaryDirectory Directory;
    const FAssetId Main = WriteMaterial(Directory, "Main", "Color = \"#808080FF\"\nRoughness = 0.25\nMetallic = 1.0\n");
    const FAssetId Red = WriteMaterial(Directory, "Red", FString::Format("BasedOn = \"{}\"\nColor = \"#FF0000FF\"\n", Main));
    const FAssetId Rough = WriteMaterial(Directory, "Rough", FString::Format("BasedOn = \"{}\"\nRoughness = 0.8\n", Red));
    const TUniquePtr<MAssetRegistry> Registry = MakeRegistry(Directory);

    const TResult<FMaterial> Loaded = LMaterialsLibrary::Load(*Registry, Rough);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->BasedOn == Red);
    CHECK(Loaded->Color == FColor(255, 0, 0, 255));
    CHECK(Loaded->Metallic == 1.0f);

    // 0.8 is the value of a new material, yet the file holds it, so it wins over the 0.25 below
    CHECK(Loaded->Roughness == 0.8f);

    const TResult<FMaterial> First = LMaterialsLibrary::Load(*Registry, Main);
    REQUIRE(First.IsOk());
    CHECK_FALSE(First->BasedOn.IsValid());
    CHECK(First->Roughness == 0.25f);
}

TEST_CASE("A material's file holds only what differs from the one it is based on")
{
    FMaterial Base;
    Base.Color = FColor(128, 128, 128, 255);
    Base.Roughness = 0.25f;
    FMaterial Material = Base;
    Material.BasedOn = FAssetId::New();
    Material.Roughness = 0.8f;

    const FString Text = LMaterialsLibrary::Write(Material, Base);
    CHECK(Text == FString::Format("[Material]\nBasedOn = \"{}\"\nRoughness = 0.8\n", Material.BasedOn));
    FMaterial Read = Base;
    REQUIRE(LMaterialsLibrary::Read(Read, Text, "Copy").IsOk());
    CHECK(Read == Material);

    CHECK(LMaterialsLibrary::Write(FMaterial(), FMaterial()) == "[Material]\n");
}

TEST_CASE("A material changes single values of the graph that the one below it is made of")
{
    const MTemporaryDirectory Directory;
    const FAssetId Main = WriteMaterial(Directory, "Main",
        "Values = [{ Name = \"Rust\", Number = 0.2 }, { Name = \"Paint\", Kind = \"Color\", Color = \"#FF0000FF\" }]\n");
    const FAssetId Old = WriteMaterial(Directory, "Old", FString::Format("BasedOn = \"{}\"\nValues = [{{ Name = \"Rust\", Number = 0.9 }}]\n", Main));
    const TUniquePtr<MAssetRegistry> Registry = MakeRegistry(Directory);
    const TResult<FMaterial> Base = LMaterialsLibrary::Load(*Registry, Main);
    const TResult<FMaterial> Loaded = LMaterialsLibrary::Load(*Registry, Old);
    REQUIRE(Base.IsOk());
    REQUIRE(Loaded.IsOk());
    REQUIRE(Loaded->Values.Num() == 2);
    CHECK(Loaded->Values[0].Number == 0.9f);
    CHECK(Loaded->Values[1].Color == FColor(255, 0, 0, 255));

    // Its file still has only the one that it changes
    const FString Text = LMaterialsLibrary::Write(*Loaded, *Base);
    CHECK(Text.Contains("Rust"));
    CHECK_FALSE(Text.Contains("Paint"));
}
