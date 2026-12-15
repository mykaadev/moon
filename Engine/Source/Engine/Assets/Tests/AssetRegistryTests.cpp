#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Reflection/Library/FPropertyText.h"
#include "Misc/Library/FSystem.h"

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("The asset registry reports an asset removed and restored under the same id")
{
    const MTemporaryDirectory Temporary;
    const FAssetId Id = FAssetId::New();
    Temporary.WriteFile("Sound.png", "first image");
    Temporary.WriteFile("Sound.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", Id));
    TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Created.IsOk());
    MAssetRegistry& Registry = *Created.GetValue();
    Registry.WatchFiles();
    const auto ReportsId = [&Registry, Id]()
    {
        for (int32 Attempt = 0; Attempt < 100; ++Attempt)
        {
            Registry.PollChanges();
            if (Registry.GetChangedAssets().Contains(Id))
            {
                return true;
            }
            FSystem::Sleep(0.05);
        }
        return false;
    };

    REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Temporary.GetPath(), "Sound.png")).IsOk());
    REQUIRE(ReportsId());
    CHECK(Registry.FindAsset(Id) == nullptr);
    Temporary.WriteFile("Sound.png", "restored image");
    REQUIRE(ReportsId());
    CHECK(Registry.FindAsset(Id) != nullptr);

    const FString Original = FPath::Combine(Temporary.GetPath(), "Sound.png");
    const FString Moved = FPath::Combine(Temporary.GetPath(), "Moved.png");
    REQUIRE(FFileSystem::Move(Original, Moved).IsOk());
    REQUIRE(FFileSystem::Move(Original + ".meta", Moved + ".meta").IsOk());
    REQUIRE(ReportsId());
    REQUIRE(Registry.FindAsset(Id) != nullptr);
    CHECK(Registry.FindAsset(Id)->SourcePath.EndsWith("Moved.png"));
}
#endif

TEST_CASE("An asset keeps its id and type through a .meta save and load")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = FAssetMetaFile::GetMetaPath(FPath::Combine(Temporary.GetPath(), "Ship.png"));

    FAssetMeta Original;
    Original.Id = FAssetId::New();
    Original.Type = "Texture";
    REQUIRE(FAssetMetaFile::Save(Original, MetaPath).IsOk());

    const TResult<FAssetMeta> Loaded = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Id == Original.Id);
    CHECK(Loaded->Type == "Texture");
}

TEST_CASE("A .meta file of a type no module loads saves back byte for byte, and the scan keeps its asset")
{
    const MTemporaryDirectory Temporary;
    const FString Text = FString::Format("[Asset]\nId = \"{}\"\nType = \"Hologram\"\n", FAssetId::New());
    Temporary.WriteFile("Ghost.holo", "bytes");
    Temporary.WriteFile("Ghost.holo.meta", Text);
    const FString MetaPath = FPath::Combine(Temporary.GetPath(), "Ghost.holo.meta");

    const TResult<FAssetMeta> Loaded = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Type == "Hologram");
    REQUIRE(FAssetMetaFile::Save(*Loaded, MetaPath).IsOk());
    const TResult<FString> Saved = FFileSystem::ReadTextFile(MetaPath);
    REQUIRE(Saved.IsOk());
    CHECK(*Saved == Text);

    const TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    REQUIRE(Registry.GetValue()->Num() == 1);
    const FAssetEntry* const Ghost = Registry.GetValue()->FindAsset(Loaded->Id);
    REQUIRE(Ghost != nullptr);
    CHECK(Ghost->Type == FName::FromRuntime("Hologram"));
    CHECK(Registry.GetValue()->GetNoun(Ghost->Type) == "hologram");
    REQUIRE(Registry.GetValue()->Rescan().IsOk());
    CHECK(Registry.GetValue()->FindAsset(Loaded->Id)->Type == FName::FromRuntime("Hologram"));
}

TEST_CASE("A mesh's import settings go under [Import] only when they differ from the defaults, and read back")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = FAssetMetaFile::GetMetaPath(FPath::Combine(Temporary.GetPath(), "Rock.glb"));

    FAssetMeta Rock;
    Rock.Id = FAssetId::New();
    Rock.Type = "Mesh";
    REQUIRE(FAssetMetaFile::Save(Rock, MetaPath).IsOk());
    const TResult<FString> Plain = FFileSystem::ReadTextFile(MetaPath);
    REQUIRE(Plain.IsOk());
    CHECK_FALSE(Plain->Contains("[Import]"));
    const TResult<FAssetMeta> Off = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Off.IsOk());
    CHECK_FALSE(Off->Import.bSelene);

    Rock.Import.bSelene = true;
    REQUIRE(FAssetMetaFile::Save(Rock, MetaPath).IsOk());
    const TResult<FString> Text = FFileSystem::ReadTextFile(MetaPath);
    REQUIRE(Text.IsOk());
    CHECK(Text->Contains("[Import]\nbSelene = true"));
    const TResult<FAssetMeta> On = FAssetMetaFile::Load(MetaPath);
    REQUIRE(On.IsOk());
    CHECK(On->Import.bSelene);

    // Only a mesh has import settings
    FAssetMeta Picture;
    Picture.Id = FAssetId::New();
    Picture.Type = "Texture";
    Picture.Import.bSelene = true;
    REQUIRE(FAssetMetaFile::Save(Picture, MetaPath).IsOk());
    const TResult<FAssetMeta> Read = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Read.IsOk());
    CHECK_FALSE(Read->Import.bSelene);
}

TEST_CASE("A mesh whose [Import] cannot be read keeps its id, with the default settings and a warning")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = FAssetMetaFile::GetMetaPath(FPath::Combine(Temporary.GetPath(), "Rock.glb"));
    const FAssetId Id = FAssetId::New();
    const FString Header = FString::Format("[Asset]\nId = \"{}\"\nType = \"Mesh\"\n\n[Import]\n", Id);

    REQUIRE(FFileSystem::WriteTextFile(MetaPath, Header + "bSelene = \"yes\"\n").IsOk());
    TArray<FString> Warnings;
    const TResult<FAssetMeta> Bad = FAssetMetaFile::Load(MetaPath, &Warnings);
    REQUIRE(Bad.IsOk());
    CHECK(Bad->Id == Id);
    CHECK_FALSE(Bad->Import.bSelene);
    CHECK(Warnings.Num() == 1);

    // A key it does not know is named, and the rest still reads
    REQUIRE(FFileSystem::WriteTextFile(MetaPath, Header + "bSelene = true\nbSlene = true\n").IsOk());
    Warnings.Clear();
    const TResult<FAssetMeta> Typo = FAssetMetaFile::Load(MetaPath, &Warnings);
    REQUIRE(Typo.IsOk());
    CHECK(Typo->Import.bSelene);
    REQUIRE(Warnings.Num() == 1);
    CHECK(Warnings[0].Contains("bSlene"));
}

TEST_CASE("The registry finds assets by id, also after a move")
{
    const MTemporaryDirectory Temporary;
    const FAssetId ShipId = FAssetId::New();
    Temporary.WriteFile("Sprites/Ship.png", "image bytes");
    Temporary.WriteFile("Sprites/Ship.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", ShipId));
    Temporary.WriteFile("README.md", "not an asset");

    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    CHECK(Registry.GetValue()->Num() == 1);
    const FAssetEntry* const Ship = Registry.GetValue()->FindAsset(ShipId);
    REQUIRE(Ship != nullptr);
    CHECK(Ship->Type == FAssetsAssetTypes::Texture);
    CHECK(Ship->SourcePath.EndsWith("Sprites/Ship.png"));

    // Moving the file with its .meta file keeps the id
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Temporary.GetPath(), "Moved")).IsOk());
    Temporary.WriteFile("Moved/Hero.png", "image bytes");
    Temporary.WriteFile("Moved/Hero.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", ShipId));
    REQUIRE(FFileSystem::DeleteDirectoryRecursively(FPath::Combine(Temporary.GetPath(), "Sprites")).IsOk());
    REQUIRE(Registry.GetValue()->Rescan().IsOk());
    REQUIRE(Registry.GetValue()->FindAsset(ShipId) != nullptr);
    CHECK(Registry.GetValue()->FindAsset(ShipId)->SourcePath.EndsWith("Moved/Hero.png"));
}

TEST_CASE("The registry reports duplicate ids and orphan .meta files")
{
    const MTemporaryDirectory Temporary;
    const FAssetId SharedId = FAssetId::New();
    Temporary.WriteFile("A.png", "a");
    Temporary.WriteFile("A.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", SharedId));
    Temporary.WriteFile("B.png", "b");
    Temporary.WriteFile("B.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", SharedId));
    Temporary.WriteFile(
        "Gone.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", FAssetId::New()));

    const TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsError());
    CHECK(Registry.GetError().Message.Contains("same asset id"));
    CHECK(Registry.GetError().Message.Contains("does not exist"));
}

TEST_CASE("A missing content directory gives an empty registry")
{
    const MTemporaryDirectory Temporary;
    const TResult<TUniquePtr<MAssetRegistry>> Registry =
        MAssetRegistry::Create(FPath::Combine(Temporary.GetPath(), "Missing"), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    CHECK(Registry.GetValue()->Num() == 0);
}

// A reflected type that holds an asset
struct FSavedAssetUser final
{
    MPROPERTY(EditAnywhere)
    FAssetId Texture;
};

TEST_CASE("A reflected asset id saves as its GUID text and reads back")
{
    const FStructInfo& User = FReflection::GetStruct<FSavedAssetUser>();
    REQUIRE(User.Properties[0].Type == EPropertyType::AssetId);

    FSavedAssetUser Value;
    CHECK(FPropertyText::Write(User, &Value).IsEmpty());
    Value.Texture = FAssetId::New();
    const FString Text = FPropertyText::Write(User, &Value);
    CHECK(Text == FString::Format("Texture = \"{}\"\n", Value.Texture.ToString()));

    FSavedAssetUser Read;
    REQUIRE(FPropertyText::Read(User, &Read, Text).IsOk());
    CHECK(Read.Texture == Value.Texture);
    CHECK(FPropertyText::Read(User, &Read, "Texture = \"not a guid\"").IsError());
}

TEST_CASE("An asset shows by its name and is found by its name, its path with or without extension, or its id")
{
    const MTemporaryDirectory Temporary;
    const auto Add = [&Temporary](FStringView Path, FStringView Type)
    {
        const FAssetId Id = FAssetId::New();
        Temporary.WriteFile(Path, "bytes");
        Temporary.WriteFile(
            FString::Format("{}.meta", Path), FString::Format("[Asset]\nId = \"{}\"\nType = \"{}\"\n", Id, Type));
        return Id;
    };
    const FAssetId Ship = Add("Sprites/Ship.png", "Texture");
    const FAssetId CrateMesh = Add("Meshes/Crate.glb", "Mesh");
    const FAssetId CratePrefab = Add("Prefabs/Crate/Crate.prefab", "Prefab");
    const FAssetId Arena = Add("Scenes/Arena/Arena.scene", "Scene");
    const FAssetId Chase = Add("Prefabs/Camera/ChaseCamera.prefab", "Prefab");
    const TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Created.IsOk());
    const MAssetRegistry& Registry = *Created.GetValue();

    // Names never show the extension; the path in Content keeps it
    CHECK(MAssetRegistry::GetDisplayName(*Registry.FindAsset(Ship)) == "Ship");
    CHECK(MAssetRegistry::GetDisplayName(*Registry.FindAsset(Arena)) == "Arena");
    CHECK(Registry.GetContentPath(*Registry.FindAsset(CratePrefab)) == "Prefabs/Crate/Crate.prefab");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(Ship)) == "Content/Sprites/Ship");

    // A scene or prefab named after its folder shows as the folder; one named otherwise keeps its name
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(CratePrefab)) == "Content/Prefabs/Crate");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(Chase)) == "Content/Prefabs/Camera/ChaseCamera");
    CHECK(Registry.Describe(*Registry.FindAsset(CratePrefab)) == "Crate \xC2\xB7 Prefab \xC2\xB7 Content/Prefabs/Crate");

    const auto Resolves = [&Registry](FStringView Text, FAssetId Wanted, TOptional<FName> Type = {})
    {
        const TResult<FAssetEntry> Entry = Type.IsSet() ? Registry.Resolve(Text, *Type) : Registry.Resolve(Text);
        INFO(Text);
        REQUIRE(Entry.IsOk());
        CHECK(Entry->Id == Wanted);
    };
    Resolves("Sprites/Ship.png", Ship);
    Resolves("Content/Sprites/Ship", Ship);
    Resolves("ship", Ship);
    Resolves("Ship.png", Ship);
    Resolves(Ship.ToString(), Ship);
    Resolves("Meshes/Crate", CrateMesh);
    Resolves("Prefabs/Crate", CratePrefab);
    Resolves("Prefabs/Crate/Crate", CratePrefab);
    Resolves("Crate", CratePrefab, FAssetsTestTypes::Prefab);
    Resolves("Crate", CrateMesh, FAssetsAssetTypes::Mesh);
    Resolves("Arena", Arena);
    Resolves("Prefabs/Camera", Chase);
    Resolves("ChaseCamera", Chase);
    Resolves("Chase Camera", Chase);
    Resolves("Content/Prefabs/Camera/ChaseCamera", Chase);

    // An ambiguous name lists its matches; a wrong type or a missing asset says so
    const TResult<FAssetEntry> Ambiguous = Registry.Resolve("Crate");
    REQUIRE(Ambiguous.IsError());
    CHECK(Ambiguous.GetError().Message.Contains("Content/Meshes/Crate (mesh)"));
    CHECK(Ambiguous.GetError().Message.Contains("Content/Prefabs/Crate (prefab)"));
    static constexpr FName Placeable[] = {FAssetsTestTypes::Prefab, FAssetsTestTypes::Scene};
    CHECK(Registry.Resolve("Crate", Placeable)->Id == CratePrefab);
    CHECK(Registry.Resolve("Ship", Placeable).GetError().Message.Contains("No prefab or scene is named 'Ship'"));
    CHECK(Registry.Resolve(Ship.ToString(), FAssetsTestTypes::Scene).IsError());
    CHECK(Registry.Resolve("Rover").IsError());
    CHECK(Registry.Resolve("Ship", FAssetsTestTypes::Scene).GetError().Message.Contains("No scene is named 'Ship'"));
}
