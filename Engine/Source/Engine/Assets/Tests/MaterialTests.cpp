#include "Assets/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Materials/Library/FMaterials.h"
#include "Meshes/MeshesTypes.h"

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

    const TResult<FMaterial> Loaded = FMaterials::Load(*Registry, Rough);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->BasedOn == Red);
    CHECK(Loaded->Color == FColor(255, 0, 0, 255));
    CHECK(Loaded->Metallic == 1.0f);

    // 0.8 is the value of a new material, yet the file holds it, so it wins over the 0.25 below
    CHECK(Loaded->Roughness == 0.8f);

    const TResult<FMaterial> First = FMaterials::Load(*Registry, Main);
    REQUIRE(First.IsOk());
    CHECK_FALSE(First->BasedOn.IsValid());
    CHECK(First->Roughness == 0.25f);
}

TEST_CASE("What a material says about the wind reaches the surfaces that show it")
{
    FMaterial Material;
    REQUIRE(FMaterials::Read(Material, "[Material]\nWind.Bend = 40.0\nWind.HeldAt = \"Top\"\nWind.Flutter = 1.5\n", "Leaf").IsOk());
    const FWindSway Wind = FMaterials::MakeMeshMaterial(Material).Wind;
    CHECK(Wind == Material.Wind);
    CHECK(Wind.Bend == 40.0f);
    CHECK(Wind.HeldAt == EWindHold::Top);
    CHECK(Wind.Flutter == 1.5f);
    CHECK_FALSE(FMaterials::MakeMeshMaterial(FMaterial()).Wind.Sways());
}

TEST_CASE("Materials based on each other in a circle are an error that names them")
{
    const MTemporaryDirectory Directory;
    const FAssetId A = FAssetId::New();
    const FAssetId B = WriteMaterial(Directory, "B", FString::Format("BasedOn = \"{}\"\n", A));
    WriteMaterial(Directory, "A", FString::Format("BasedOn = \"{}\"\n", B), A);
    const FAssetId Self = FAssetId::New();
    WriteMaterial(Directory, "Self", FString::Format("BasedOn = \"{}\"\n", Self), Self);
    const TUniquePtr<MAssetRegistry> Registry = MakeRegistry(Directory);

    const TResult<FMaterial> Circle = FMaterials::Load(*Registry, A);
    REQUIRE(Circle.IsError());
    CHECK(Circle.GetError().Message.Contains("based on itself"));
    CHECK(Circle.GetError().Message.Contains("A, B"));
    CHECK(FMaterials::Load(*Registry, Self).IsError());
}

TEST_CASE("A material cannot be based on itself or on one that is based on it, which is known before its file changes")
{
    const MTemporaryDirectory Directory;
    const FAssetId A = WriteMaterial(Directory, "A", "");
    const FAssetId B = WriteMaterial(Directory, "B", FString::Format("BasedOn = \"{}\"\n", A));
    const FAssetId C = WriteMaterial(Directory, "C", FString::Format("BasedOn = \"{}\"\n", B));
    const TUniquePtr<MAssetRegistry> Registry = MakeRegistry(Directory);

    CHECK(FMaterials::CheckBase(*Registry, A, A).IsError());
    const TResult<void> Circle = FMaterials::CheckBase(*Registry, A, C);
    REQUIRE(Circle.IsError());
    CHECK(Circle.GetError().Message.Contains("'A' would be based on itself"));
    CHECK(FMaterials::CheckBase(*Registry, C, A).IsOk());
    CHECK(FMaterials::CheckBase(*Registry, A, FAssetId()).IsOk());
    CHECK(FMaterials::CheckBase(*Registry, A, FAssetId::New()).IsError());
}

TEST_CASE("A material without its file, or based on a missing one, is an error")
{
    const MTemporaryDirectory Directory;
    const FAssetId Orphan = WriteMaterial(Directory, "Orphan", FString::Format("BasedOn = \"{}\"\n", FAssetId::New()));
    const FAssetId Broken = WriteMaterial(Directory, "Broken", "Roughness = \"very\"\n");
    const TUniquePtr<MAssetRegistry> Registry = MakeRegistry(Directory);

    CHECK(FMaterials::Load(*Registry, FAssetId::New()).IsError());
    CHECK(FMaterials::Load(*Registry, FAssetId()).IsError());
    const TResult<FMaterial> NoParent = FMaterials::Load(*Registry, Orphan);
    REQUIRE(NoParent.IsError());
    CHECK(NoParent.GetError().Message.Contains("Orphan"));
    const TResult<FMaterial> BadValue = FMaterials::Load(*Registry, Broken);
    REQUIRE(BadValue.IsError());
    CHECK(BadValue.GetError().Message.Contains("Broken"));
}

TEST_CASE("A material's file holds only what differs from the one it is based on")
{
    FMaterial Base;
    Base.Color = FColor(128, 128, 128, 255);
    Base.Roughness = 0.25f;
    FMaterial Material = Base;
    Material.BasedOn = FAssetId::New();
    Material.Roughness = 0.8f;

    const FString Text = FMaterials::Write(Material, Base);
    CHECK(Text == FString::Format("[Material]\nBasedOn = \"{}\"\nRoughness = 0.8\n", Material.BasedOn));
    FMaterial Read = Base;
    REQUIRE(FMaterials::Read(Read, Text, "Copy").IsOk());
    CHECK(Read == Material);

    CHECK(FMaterials::Write(FMaterial(), FMaterial()) == "[Material]\n");
}

TEST_CASE("Saving a material keeps its own values when it is based on another one")
{
    const MTemporaryDirectory Directory;
    const FAssetId Smooth = WriteMaterial(Directory, "Smooth", "Roughness = 0.25\n");
    const FAssetId Metal = WriteMaterial(Directory, "Metal", "Metallic = 1.0\n");
    const FAssetId Red = WriteMaterial(Directory, "Red", FString::Format("BasedOn = \"{}\"\nColor = \"#FF0000FF\"\n", Smooth));
    const TUniquePtr<MAssetRegistry> Registry = MakeRegistry(Directory);

    FMaterial Material = FMaterials::Load(*Registry, Red).GetValue();
    const FMaterial Base = FMaterials::Load(*Registry, Smooth).GetValue();
    Material.BasedOn = Metal;
    const TResult<FMaterial> Saved = FMaterials::Save(*Registry, Red, Material, Base);
    REQUIRE(Saved.IsOk());
    CHECK(Saved->Color == FColor(255, 0, 0, 255));
    CHECK(Saved->Metallic == 1.0f);
    CHECK(Saved->Roughness == 0.8f);
    const FString Text = Registry->LoadText(Red, FAssetsAssetTypes::Material).GetValue();
    CHECK(Text == FString::Format("[Material]\nBasedOn = \"{}\"\nColor = \"#FF0000FF\"\n", Metal));

    // A circle is refused, and the file stays as it was
    FMaterial Circle = Saved.GetValue();
    Circle.BasedOn = Red;
    CHECK(FMaterials::Save(*Registry, Red, Circle, FMaterials::Load(*Registry, Metal).GetValue()).IsError());
    CHECK(Registry->LoadText(Red, FAssetsAssetTypes::Material).GetValue() == Text);
}

TEST_CASE("A material becomes a mesh's material in linear light")
{
    FMaterial Material;
    Material.Color = FColor(255, 0, 0, 10);
    Material.Metallic = 1.0f;
    Material.Roughness = 0.5f;
    Material.Emissive = FColor(0, 255, 0, 255);
    Material.EmissiveStrength = 200.0f;

    const FMeshMaterial Surface = FMaterials::MakeMeshMaterial(Material);
    CHECK(Surface.BaseColor.R == 1.0f);
    CHECK(Surface.BaseColor.G == 0.0f);
    CHECK(Surface.BaseColor.A == 1.0f);
    CHECK(Surface.Metallic == 1.0f);
    CHECK(Surface.Roughness == 0.5f);
    CHECK(Surface.Emissive.G == doctest::Approx(200.0f));
    CHECK(Surface.Emissive.R == 0.0f);
    CHECK(Surface.BaseColorImage == IndexNone);
    CHECK_FALSE(Surface.ColorMap.IsValid());
    CHECK(Surface.Tiling == 1.0f);
}

TEST_CASE("Glass hides by its opacity, and water takes its look along")
{
    FMaterial Material;
    Material.Kind = EMaterialKind::Glass;
    Material.Opacity = 0.25f;
    CHECK(FMaterials::MakeMeshMaterial(Material).Kind == EMaterialKind::Glass);
    CHECK(FMaterials::MakeMeshMaterial(Material).BaseColor.A == 0.25f);
    Material.Kind = EMaterialKind::Water;
    Material.Water.WaveHeight = 9.0f;
    const FMeshMaterial Surface = FMaterials::MakeMeshMaterial(Material);
    CHECK(Surface.Kind == EMaterialKind::Water);
    CHECK(Surface.Water == Material.Water);
    CHECK(Surface.BaseColor.A == 1.0f);
}

TEST_CASE("The images of a material file reach the mesh material")
{
    FMaterial Material;
    Material.ColorMap = FAssetId::New();
    Material.NormalMap = FAssetId::New();
    Material.NormalStrength = 0.5f;
    Material.OrmMap = FAssetId::New();
    Material.Tiling = 3.0f;

    const FMeshMaterial Surface = FMaterials::MakeMeshMaterial(Material);
    CHECK(Surface.ColorMap == Material.ColorMap);
    CHECK(Surface.NormalMap == Material.NormalMap);
    CHECK(Surface.NormalScale == 0.5f);
    CHECK(Surface.OrmMap == Material.OrmMap);
    CHECK(Surface.Tiling == 3.0f);
}
