#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FAssetFiles.h"
#include "Commands/Library/FAuthoringCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "World/FWorldAssetTypes.h"

#include <doctest/doctest.h>

TEST_CASE("A scene object's name is not an asset reference or dependency")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonReferenceTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};

    const FAssetId Texture = FAssetId::New();
    const FAssetId Scene = FAssetId::New();
    const FString ImageFile = FPath::Combine(Directory, "Image.png");
    const FString SceneFile = FPath::Combine(Directory, "Arena/Arena.scene");
    const FString ObjectFile = FPath::Combine(FScene::GetObjectsDirectory(SceneFile), "Object.toml");
    REQUIRE(FFileSystem::WriteTextFile(ImageFile, "image").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(ImageFile + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", Texture)).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(SceneFile, "[Scene]\nFormat = 1\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(SceneFile + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Scene\"\n", Scene)).IsOk());
    const FString Named = FString::Format("[Object]\nName = \"A note containing {}\"\n", Texture);
    REQUIRE(FFileSystem::WriteTextFile(ObjectFile, Named).IsOk());
    CHECK(FAssetFiles::FindInText(Named, Texture.ToString()).Num() == 1); // Other text formats remain conservative.
    CHECK(FAssetFiles::FindInText(FString::Format("invalid {} = [", Texture), Texture.ToString(), true).Num() == 1);

    MAssetTypes Types;
    FAssetsAssetTypes::Register(Types);
    FWorldAssetTypes::Register(Types);
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Directory, Types);
    REQUIRE(Registry.IsOk());
    const FAssetCommandContext Context{.Assets = Registry.GetValue().Get(), .ProjectFile = {}};
    CHECK(FAssetCommands::FindReferences(Texture, Context).IsEmpty());
    CHECK(FAssetCommands::FindDependencies(Scene, Context).IsEmpty());

    REQUIRE(FFileSystem::WriteTextFile(ObjectFile, Named + FString::Format("\n[Components.Sprite]\nTexture = \"{}\"\n", Texture)).IsOk());
    const TArray<FAssetReference> References = FAssetCommands::FindReferences(Texture, Context);
    REQUIRE(References.Num() == 1);
    CHECK(References[0].Field == "Sprite.Texture");
    const TArray<FAssetId> Dependencies = FAssetCommands::FindDependencies(Scene, Context);
    REQUIRE(Dependencies.Num() == 1);
    CHECK(Dependencies[0] == Texture);
}

TEST_CASE("Asset references include unsaved changes in an open prefab")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonReferenceTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    struct FCleanup final
    {
        FString Path;
        ~FCleanup() { (void)FFileSystem::DeleteDirectoryRecursively(Path); }
    } Cleanup{Directory};
    const FAssetId Texture = FAssetId::New();
    const FAssetId Prefab = FAssetId::New();
    const FString ImageFile = FPath::Combine(Directory, "Image.png");
    const FString PrefabFile = FPath::Combine(Directory, "Crate/Crate.prefab");
    REQUIRE(FFileSystem::WriteTextFile(ImageFile, "image").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(ImageFile + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", Texture)).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(PrefabFile, "[Prefab]\nFormat = 1\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(PrefabFile + ".meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Prefab\"\n", Prefab)).IsOk());
    MAssetTypes AssetTypes;
    FAssetsAssetTypes::Register(AssetTypes);
    FWorldAssetTypes::Register(AssetTypes);
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Directory, AssetTypes);
    REQUIRE(Registry.IsOk());
    MComponentRegistry Types;
    TUniquePtr<MWorld> World = MWorld::Create();
    MTransactions Transactions(*World, Types);
    MSceneDocument Document(Transactions, Types, Directory);
    REQUIRE(Document.Open(PrefabFile).IsOk());
    const MEntity Entity = World->CreateEntity("Unsaved sprite");
    Entity.SetId(FEntityId::New());
    Entity.AddComponent<FSpriteComponent>({.Texture = Texture});

    const FAssetCommandContext Context = FAuthoringCommands::MakeAssetContext({
        .Assets = Registry.GetValue().Get(),
        .Types = &Types,
        .ProjectFile = {},
        .GetDocuments = [&Document]() { return TArray<MSceneDocument*>{&Document}; },
    });
    CHECK(FAssetCommands::FindReferences(Texture, Context).Num() == 1);
    CHECK(FAssetCommands::FindDependencies(Prefab, Context).Contains(Texture));
    Entity.RemoveComponent<FSpriteComponent>();
    CHECK(FAssetCommands::FindReferences(Texture, Context).IsEmpty());
    CHECK(FAssetCommands::FindDependencies(Prefab, Context).IsEmpty());
}
