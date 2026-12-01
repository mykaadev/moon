#include "AssetMeta.h"
#include "AssetRegistry.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/Level.h"
#include "World/Prefab.h"

#include <doctest/doctest.h>

// A content folder with the prefab Prefabs/Rock: a rock sprite with a crystal child
class FPrefabTestContent final
{
public: // Functions
    FPrefabTestContent()
    {
        // The prefab's objects, made in a world of their own and written as a level's are
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const FEntity Rock = Source->CreateEntity("Rock");
        Rock.SetId(FEntityId::New());
        Rock.Add<FTransformComponent>();
        Rock.Add<FSpriteComponent>({.Size = {64.0f, 64.0f}, .Tint = FColor::FromHex(0x808080)});
        const FEntity Crystal = Source->CreateEntity("Crystal");
        Crystal.SetId(FEntityId::New());
        Crystal.Add<FTransformComponent>();
        Crystal.Add<FSpriteComponent>({.Size = {16.0f, 16.0f}});
        REQUIRE(Crystal.SetParent(Rock));
        REQUIRE(FFileSystem::CreateDirectories(FLevel::GetObjectsDirectory(PrefabFile)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(PrefabFile, MPrefabLibrary::MakePrefabFileText()).IsOk());
        for (const FEntity Entity : {Rock, Crystal})
        {
            REQUIRE(FFileSystem::WriteTextFile(FLevel::GetObjectFile(PrefabFile, Entity.GetId()), FLevel::WriteObject(Entity, Types)).IsOk());
        }
        RockSource = Rock.GetId();
        FAssetMeta Meta;
        Meta.Id = PrefabId;
        Meta.Type = EAssetType::Prefab;
        REQUIRE(Meta.Save(FAssetMeta::GetMetaPath(PrefabFile)).IsOk());
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content);
        REQUIRE(Created.IsOk());
        Registry = Created.StealValue();
        Library = MakeUnique<MPrefabLibrary>(*Registry, Types);
    }

    ~FPrefabTestContent() { (void)FFileSystem::DeleteDirectoryRecursively(Content); }

    FPrefabTestContent(const FPrefabTestContent&) = delete;
    FPrefabTestContent& operator=(const FPrefabTestContent&) = delete;

public: // Variables
    FString Content = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    FString PrefabFile = FPath::Combine(Content, "Prefabs/Rock/Rock.prefab");
    FAssetId PrefabId = FAssetId::New();
    FEntityId RockSource;
    MComponentRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MPrefabLibrary> Library;
};

TEST_CASE("A prefab instance has new ids, links to the prefab, and keeps its children")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const TResult<FEntity> First = Test.Library->Instantiate(*World, Test.PrefabId);
    const TResult<FEntity> Second = Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(First.IsOk());
    REQUIRE(Second.IsOk());
    CHECK(World->GetEntityCount() == 4);
    CHECK(First->GetName() == "Rock");
    CHECK(First->GetId() != Second->GetId());
    CHECK(First->GetId() != Test.RockSource);
    CHECK(First->Get<FPrefabLinkComponent>().Prefab == Test.PrefabId);
    CHECK(First->Get<FPrefabLinkComponent>().Source == Test.RockSource);
    CHECK(MPrefabLibrary::GetInstanceEntities(*First).Num() == 2);
    const FEntity Crystal = MPrefabLibrary::GetInstanceEntities(*First)[1];
    CHECK(Crystal.GetParent() == *First);
    CHECK(MPrefabLibrary::FindInstanceRoot(Crystal) == *First);
    CHECK(Test.Library->Instantiate(*World, FAssetId::New()).IsError());
}

TEST_CASE("A level saves only an instance's differences, and a prefab change reaches the values it did not change")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    const FEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    Changed.Get<FSpriteComponent>().Tint = FColor::FromHex(0xFF0000);
    Changed.Get<FTransformComponent>().Local.Location = {100.0f, 0.0f, 0.0f};

    // The untouched instance writes no component tables; the changed one writes its tint and place
    const FString UntouchedText = FLevel::WriteObject(Untouched, Test.Types, Test.Library.Get());
    CHECK(UntouchedText.Contains(FString::Format("Prefab = \"{}\"", Test.PrefabId.ToString())));
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    const FString ChangedText = FLevel::WriteObject(Changed, Test.Types, Test.Library.Get());
    CHECK(ChangedText.Contains("[Components.Sprite]\nTint = \"#FF0000FF\""));
    CHECK_FALSE(ChangedText.Contains("Size"));

    // The prefab's tint changes on disk; read back, only the untouched instance follows it
    const FEntity Source = Test.Library->FindSource(Test.PrefabId, Test.RockSource);
    Source.Get<FSpriteComponent>().Tint = FColor::FromHex(0x00FF00);
    REQUIRE(FFileSystem::WriteTextFile(FLevel::GetObjectFile(Test.PrefabFile, Test.RockSource), FLevel::WriteObject(Source, Test.Types)).IsOk());
    Test.Library->Forget(Test.PrefabId);
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {ChangedText, UntouchedText};
    const TResult<TArray<FEntity>> Read = FLevel::ReadObjects(*Loaded, Test.Types, Texts, Test.Library.Get());
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].Get<FSpriteComponent>().Tint == FColor::FromHex(0xFF0000));
    CHECK((*Read)[0].Get<FSpriteComponent>().Size == FVector2{64.0f, 64.0f});
    CHECK((*Read)[0].Get<FTransformComponent>().Local.Location.X == 100.0f);
    CHECK((*Read)[1].Get<FSpriteComponent>().Tint == FColor::FromHex(0x00FF00));
    CHECK((*Read)[1].Get<FPrefabLinkComponent>().Source == Test.RockSource);
    CHECK(FLevel::WriteObject((*Read)[0], Test.Types, Test.Library.Get()) == ChangedText);
}
