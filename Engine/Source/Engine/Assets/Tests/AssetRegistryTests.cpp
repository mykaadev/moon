#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Reflection/Library/FPropertyText.h"

TEST_CASE("An asset keeps its id and type through a .meta save and load")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = FAssetMetaFile::GetMetaPath(FPath::Combine(Temporary.GetPath(), "Ship.png"));

    FAssetMeta Original;
    Original.Id = FAssetId::New();
    Original.Type = EAssetType::Texture;
    REQUIRE(FAssetMetaFile::Save(Original, MetaPath).IsOk());

    const TResult<FAssetMeta> Loaded = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Id == Original.Id);
    CHECK(Loaded->Type == EAssetType::Texture);
}

TEST_CASE("The registry finds assets by id, also after a move")
{
    const MTemporaryDirectory Temporary;
    const FAssetId ShipId = FAssetId::New();
    Temporary.WriteFile("Sprites/Ship.png", "image bytes");
    Temporary.WriteFile("Sprites/Ship.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", ShipId));
    Temporary.WriteFile("README.md", "not an asset");

    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath());
    REQUIRE(Registry.IsOk());
    CHECK(Registry.GetValue()->Num() == 1);
    const FAssetEntry* const Ship = Registry.GetValue()->Find(ShipId);
    REQUIRE(Ship != nullptr);
    CHECK(Ship->Type == EAssetType::Texture);
    CHECK(Ship->SourcePath.EndsWith("Sprites/Ship.png"));

    // Moving the file with its .meta file keeps the id
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Temporary.GetPath(), "Moved")).IsOk());
    Temporary.WriteFile("Moved/Hero.png", "image bytes");
    Temporary.WriteFile("Moved/Hero.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", ShipId));
    REQUIRE(FFileSystem::DeleteDirectoryRecursively(FPath::Combine(Temporary.GetPath(), "Sprites")).IsOk());
    REQUIRE(Registry.GetValue()->Rescan().IsOk());
    REQUIRE(Registry.GetValue()->Find(ShipId) != nullptr);
    CHECK(Registry.GetValue()->Find(ShipId)->SourcePath.EndsWith("Moved/Hero.png"));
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

    const TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath());
    REQUIRE(Registry.IsError());
    CHECK(Registry.GetError().Message.Contains("same asset id"));
    CHECK(Registry.GetError().Message.Contains("does not exist"));
}

TEST_CASE("A missing content directory gives an empty registry")
{
    const MTemporaryDirectory Temporary;
    const TResult<TUniquePtr<MAssetRegistry>> Registry =
        MAssetRegistry::Create(FPath::Combine(Temporary.GetPath(), "Missing"));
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
    REQUIRE(User.Properties[0].Kind == EPropertyKind::AssetId);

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
