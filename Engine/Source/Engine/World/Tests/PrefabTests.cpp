#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "World/FEntityRef.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

// A behavior that turns its entity, which the rock prefab has
class MPrefabTestSpin final : public MBehavior
{
public: // Functions
    void OnFixedUpdate(float FixedDeltaTime) override { Angle += Speed * FixedDeltaTime; }

public: // Variables
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;

    /** What it turns around */
    MPROPERTY(EditAnywhere)
    FEntityRef Around;

    /** A note, which may hold any text */
    MPROPERTY(EditAnywhere)
    FString Note;

    /** How far it has turned */
    float Angle = 0.0f;
};

// A content folder with the prefab Prefabs/Rock: a rock sprite that spins, with a crystal child
class FPrefabTestContent final
{
public: // Functions
    /** The content; with bSpinAroundCrystal, the rock's spin names the crystal */
    explicit FPrefabTestContent(bool bSpinAroundCrystal = false)
    {
        // The prefab's objects, made in a world of their own and written as a scene's are
        Types.Register<MPrefabTestSpin>();
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const MEntity Rock = Source->CreateEntity("Rock");
        Rock.SetId(FEntityId::New());
        Rock.AddComponent<FTransformComponent>();
        FSpriteComponent RockSprite;
        RockSprite.Size = FVector2(64.0f, 64.0f);
        RockSprite.Tint = FColor::FromHex(0x808080);
        Rock.AddComponent(RockSprite);
        Rock.AddBehavior<MPrefabTestSpin>().Speed = 20.0f;
        const MEntity Crystal = Source->CreateEntity("Crystal");
        Crystal.SetId(FEntityId::New());
        Crystal.AddComponent<FTransformComponent>();
        Crystal.AddComponent<FSpriteComponent>().Size = FVector2(16.0f, 16.0f);
        REQUIRE(Crystal.SetParent(Rock));
        if (bSpinAroundCrystal)
        {
            Rock.FindBehavior<MPrefabTestSpin>()->Around = FEntityRef::To(Crystal);
            Rock.FindBehavior<MPrefabTestSpin>()->Note = Crystal.GetId().ToString();
        }
        CrystalSource = Crystal.GetId();
        REQUIRE(FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(PrefabFile)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(PrefabFile, MPrefabLibrary::MakePrefabFileText()).IsOk());
        for (const MEntity Entity : {Rock, Crystal})
        {
            REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(PrefabFile, Entity.GetId()), FScene::WriteObject(Entity, Types)).IsOk());
        }
        RockSource = Rock.GetId();
        FAssetMeta Meta;
        Meta.Id = PrefabId;
        Meta.Type = "Prefab";
        REQUIRE(FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(PrefabFile)).IsOk());
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().GetRegistry<MAssetTypes>());
        REQUIRE(Created.IsOk());
        Registry = Created.StealValue();
        Session.Seed(*Registry);
        Session.Seed(Types);
        Library = &Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
        Session.Start();
    }

    ~FPrefabTestContent() { (void)FFileSystem::DeleteDirectoryRecursively(Content); }

    FPrefabTestContent(const FPrefabTestContent&) = delete;
    FPrefabTestContent& operator=(const FPrefabTestContent&) = delete;

public: // Variables
    FString Content = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    FString PrefabFile = FPath::Combine(Content, "Prefabs/Rock/Rock.prefab");
    FAssetId PrefabId = FAssetId::New();
    FEntityId RockSource;
    FEntityId CrystalSource;
    MComponentRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    MSession Session;
    MPrefabLibrary* Library = nullptr;
};

TEST_CASE("A prefab instance has new ids, links to the prefab, and keeps its children")
{
    FPrefabTestContent Test(true);
    const TUniquePtr<MWorld> World = MWorld::Create();
    const TResult<MEntity> First = Test.Library->Instantiate(*World, Test.PrefabId);
    const TResult<MEntity> Second = Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(First.IsOk());
    REQUIRE(Second.IsOk());
    CHECK(World->GetEntityCount() == 4);
    CHECK(First->GetName() == "Rock");
    CHECK(First->GetId() != Second->GetId());
    CHECK(First->GetId() != Test.RockSource);
    CHECK(First->GetComponent<FPrefabLinkComponent>().Prefab == Test.PrefabId);
    CHECK(First->GetComponent<FPrefabLinkComponent>().Path.IsEmpty());
    CHECK(MPrefabLibrary::GetInstanceEntities(*First).Num() == 2);
    const MEntity Crystal = MPrefabLibrary::GetInstanceEntities(*First)[1];
    CHECK(Crystal.GetParent() == *First);
    CHECK(MPrefabLibrary::FindInstanceRoot(Crystal) == *First);
    CHECK_FALSE(MPrefabLibrary::IsSavedAsObject(Crystal));
    CHECK(Test.Library->Instantiate(*World, FAssetId::New()).IsError());

    // A reference inside the prefab points into the instance; text that only looks like an id stays as it is
    const MPrefabTestSpin* const Spin = First->FindBehavior<MPrefabTestSpin>();
    REQUIRE(Spin != nullptr);
    CHECK(Spin->Speed == 20.0f);
    CHECK(Spin->Around.Resolve(*World) == Crystal);
    CHECK(Spin->Note == Test.CrystalSource.ToString());
    CHECK(Test.Library->Instantiate(*World, Test.PrefabId, MEntity(), First->GetId()).IsError());

    // The same root id gives the same ids inside, so references to them hold each time a scene opens
    const TUniquePtr<MWorld> Again = MWorld::Create();
    const TResult<MEntity> Same = Test.Library->Instantiate(*Again, Test.PrefabId, MEntity(), First->GetId());
    REQUIRE(Same.IsOk());
    CHECK(MPrefabLibrary::GetInstanceEntities(*Same)[1].GetId() == Crystal.GetId());
}

TEST_CASE("A scene saves only an instance's differences, and a prefab change reaches the values it did not change")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    const MEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    Changed.EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0xFF0000);
    Changed.EditComponent<FTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);

    // The untouched instance writes no component tables; the changed one writes its tint and place
    const FString UntouchedText = FScene::WriteObject(Untouched, Test.Types, Test.Library);
    CHECK(UntouchedText.Contains(FString::Format("Prefab = \"{}\"", Test.PrefabId.ToString())));
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    const FString ChangedText = FScene::WriteObject(Changed, Test.Types, Test.Library);
    CHECK(ChangedText.Contains("[Components.Sprite]\nTint = \"#FF0000FF\""));
    CHECK_FALSE(ChangedText.Contains("Size"));

    // The prefab's tint changes on disk; read back, only the untouched instance follows it
    const MEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0x00FF00);
    REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(Test.PrefabFile, Test.RockSource), FScene::WriteObject(Source, Test.Types)).IsOk());
    Test.Library->Forget();
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {ChangedText, UntouchedText};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0xFF0000));
    CHECK((*Read)[0].GetComponent<FSpriteComponent>().Size == FVector2(64.0f, 64.0f));
    CHECK((*Read)[0].GetComponent<FTransformComponent>().Local.Location.X == 100.0f);
    CHECK((*Read)[1].GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0x00FF00));
    CHECK(MPrefabLibrary::GetInstanceEntities((*Read)[1]).Num() == 2);
    CHECK(FScene::WriteObject((*Read)[0], Test.Types, Test.Library) == ChangedText);
}

TEST_CASE("An instance's behavior has the prefab's values, saves only what it changes, and follows the prefab in the rest")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    const MEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(Changed.FindBehavior<MPrefabTestSpin>() != nullptr);
    CHECK(Changed.FindBehavior<MPrefabTestSpin>()->Speed == 20.0f);
    Changed.FindBehavior<MPrefabTestSpin>()->Speed = 30.0f;

    const FString UntouchedText = FScene::WriteObject(Untouched, Test.Types, Test.Library);
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    const FString ChangedText = FScene::WriteObject(Changed, Test.Types, Test.Library);
    CHECK(ChangedText.Contains("[Components.PrefabTestSpin]\nSpeed = 30.0\n"));
    CHECK_FALSE(ChangedText.Contains("bEnabled"));

    // The prefab's speed changes on disk; read back, only the untouched instance follows it
    const MEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.FindBehavior<MPrefabTestSpin>()->Speed = 60.0f;
    REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(Test.PrefabFile, Test.RockSource), FScene::WriteObject(Source, Test.Types)).IsOk());
    Test.Library->Forget();
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {ChangedText, UntouchedText};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].GetBehaviors().Num() == 1);
    CHECK((*Read)[0].FindBehavior<MPrefabTestSpin>()->Speed == 30.0f);
    CHECK((*Read)[1].FindBehavior<MPrefabTestSpin>()->Speed == 60.0f);

    // The instances' behaviors run in the world they were read into
    Loaded->FixedUpdate(1.0f);
    CHECK((*Read)[1].FindBehavior<MPrefabTestSpin>()->Angle == 60.0f);
}

TEST_CASE("What an instance changes on its other entities is saved by path, and read back onto the same ids")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = *Test.Library->Instantiate(*World, Test.PrefabId);
    const MEntity Crystal = MPrefabLibrary::GetInstanceEntities(Rock)[1];
    const FString Path = Crystal.GetComponent<FPrefabLinkComponent>().Path;
    Crystal.SetName("Big Crystal");
    Crystal.SetActive(false);
    Crystal.EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0xFF8040);

    const FString Text = FScene::WriteObject(Rock, Test.Types, Test.Library);
    CHECK(Text.Contains(FString::Format("[Overrides.{}]\nName = \"Big Crystal\"\nbActive = false", Path)));
    CHECK(Text.Contains(FString::Format("[Overrides.{}.Components.Sprite]\nTint = \"#FF8040FF\"", Path)));
    CHECK_FALSE(Text.Contains("Size"));
    CHECK(FScene::GetObjectEntities(*World).Num() == 1);

    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {Text};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    const MEntity ReadCrystal = Loaded->FindById(Crystal.GetId());
    REQUIRE(ReadCrystal.IsValid());
    CHECK(ReadCrystal.GetName() == "Big Crystal");
    CHECK_FALSE(ReadCrystal.IsActiveSelf());
    CHECK(ReadCrystal.GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0xFF8040));
    CHECK(ReadCrystal.GetComponent<FSpriteComponent>().Size == FVector2(16.0f, 16.0f));
    CHECK(FScene::WriteObject((*Read)[0], Test.Types, Test.Library) == Text);
}

TEST_CASE("Prefabs nest, a change to the inner prefab reaches through, and a scene places as an instance without its settings")
{
    FPrefabTestContent Test;

    // The prefab Cluster: a root with a Rock instance under it, whose crystal it changes
    const TUniquePtr<MWorld> Making = MWorld::Create();
    const MEntity Cluster = Making->CreateEntity("Cluster");
    Cluster.SetId(FEntityId::New());
    Cluster.AddComponent<FTransformComponent>();
    const MEntity Inner = *Test.Library->Instantiate(*Making, Test.PrefabId, Cluster);
    MPrefabLibrary::GetInstanceEntities(Inner)[1].EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0x0000FF);
    const FString ClusterFile = FPath::Combine(Test.Content, "Prefabs/Cluster/Cluster.prefab");
    REQUIRE(FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(ClusterFile)).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(ClusterFile, MPrefabLibrary::MakePrefabFileText()).IsOk());
    for (const MEntity Object : FScene::GetObjectEntities(*Making))
    {
        REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(ClusterFile, Object.GetId()), FScene::WriteObject(Object, Test.Types, Test.Library)).IsOk());
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Prefab";
    REQUIRE(FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(ClusterFile)).IsOk());

    // The Arena scene: its settings, a plain entity and a Rock instance
    const FString ArenaFile = FPath::Combine(Test.Content, "Scenes/Arena/Arena.scene");
    const TUniquePtr<MWorld> Arena = MWorld::Create();
    const MEntity Settings = Arena->CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    Settings.AddComponent<FSceneSettingsComponent>();
    const MEntity Floor = Arena->CreateEntity("Floor");
    Floor.SetId(FEntityId::New());
    Floor.AddComponent<FTransformComponent>();
    (void)*Test.Library->Instantiate(*Arena, Test.PrefabId);
    REQUIRE(FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(ArenaFile)).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(ArenaFile, FScene::MakeSceneFileText()).IsOk());
    for (const MEntity Object : FScene::GetObjectEntities(*Arena))
    {
        REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(ArenaFile, Object.GetId()), FScene::WriteObject(Object, Test.Types, Test.Library)).IsOk());
    }
    FAssetMeta ArenaMeta;
    ArenaMeta.Id = FAssetId::New();
    ArenaMeta.Type = "Scene";
    REQUIRE(FAssetMetaFile::Save(ArenaMeta, FAssetMetaFile::GetMetaPath(ArenaFile)).IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    // An instance of Cluster holds the rock and its crystal, all of them part of the Cluster instance
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Placed = *Test.Library->Instantiate(*World, Meta.Id);
    const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Placed);
    REQUIRE(Members.Num() == 3);
    CHECK(Members[2].GetComponent<FPrefabLinkComponent>().Path == FString::Format("{}_{}", Members[1].GetComponent<FPrefabLinkComponent>().Path, Test.Library->GetPaths(Test.PrefabId)[1]));
    CHECK(Members[2].GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0x0000FF));

    // The Rock prefab turns green on disk: the cluster's rock follows; its crystal keeps the cluster's blue
    const MEntity RockSource = Test.Library->FindPath(Test.PrefabId, "");
    RockSource.EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0x00FF00);
    REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(Test.PrefabFile, Test.RockSource), FScene::WriteObject(RockSource, Test.Types)).IsOk());
    Test.Library->Forget();
    const TUniquePtr<MWorld> Next = MWorld::Create();
    const TArray<MEntity> NextMembers = MPrefabLibrary::GetInstanceEntities(*Test.Library->Instantiate(*Next, Meta.Id));
    CHECK(NextMembers[1].GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0x00FF00));
    CHECK(NextMembers[2].GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0x0000FF));

    // The scene as an instance: a root named after it, its entities under it, and no settings
    const TResult<MEntity> Scene = Test.Library->Instantiate(*Next, ArenaMeta.Id);
    REQUIRE(Scene.IsOk());
    CHECK(Scene->GetName() == "Arena");
    CHECK(Test.Library->IsScene(ArenaMeta.Id));
    CHECK(MPrefabLibrary::GetInstanceEntities(*Scene).Num() == 4);
    CHECK_FALSE(FScene::FindSettings(*Next).IsValid());
}
