#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <doctest/doctest.h>

TEST_CASE("Importing gives each new content file an id once, and keeps existing ids")
{
    const FString Root =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Root, "Sprites")).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Root, "Sprites/Ship.png"), "image").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Root, "Font.ttf"), "font").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Root, "Game.toml"), "Title = \"x\"\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Root, "README.md"), "not an asset").IsOk());

    const TResult<int32> First = FAssetImporter::ImportNewFiles(Root);
    REQUIRE(First.IsOk());
    CHECK(First.GetValue() == 3);
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Root, "README.md.meta")));

    const TResult<FAssetMeta> Ship = FAssetMetaFile::Load(FPath::Combine(Root, "Sprites/Ship.png.meta"));
    REQUIRE(Ship.IsOk());
    CHECK(Ship->Type == EAssetType::Texture);
    CHECK(FAssetMetaFile::Load(FPath::Combine(Root, "Font.ttf.meta"))->Type == EAssetType::Font);
    CHECK(FAssetMetaFile::Load(FPath::Combine(Root, "Game.toml.meta"))->Type == EAssetType::Data);

    // A second import finds nothing new and leaves the ids alone
    const TResult<int32> Second = FAssetImporter::ImportNewFiles(Root);
    REQUIRE(Second.IsOk());
    CHECK(Second.GetValue() == 0);
    CHECK(FAssetMetaFile::Load(FPath::Combine(Root, "Sprites/Ship.png.meta"))->Id == Ship->Id);

    (void)FFileSystem::DeleteDirectoryRecursively(Root);
}
