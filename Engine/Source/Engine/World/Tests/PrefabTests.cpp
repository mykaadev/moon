#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "World/FEntityRef.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"
#include "PrefabTestTypes.h"

#include <doctest/doctest.h>

// A content folder with the prefab Prefabs/Rock: a rock sprite that spins, with a crystal child
/** Puts Object in the entity folder of the scene or prefab file File, in the content folder Root, in place of the object with its id */
static void ReplaceObject(FStringView Root, FStringView File, FStringView Object)
{
    const FString Entities = FScene::GetEntitiesDirectory(Root, FAssetFile::LoadMetaOf(File).Id);
    const TOptional<FEntityId> Id = FEntityId::Parse(FScene::GetObjectId(Object));
    REQUIRE(Id.IsSet());
    REQUIRE(FFileSystem::WriteTextFile(FScene::GetEntityFile(Entities, *Id), FScene::Tidy(Object)).IsOk());
}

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
        const FString Objects[] = {FScene::WriteObject(Rock, Types), FScene::WriteObject(Crystal, Types)};
        REQUIRE(FScene::CreateFile(PrefabFile, FWorldAssetTypes::Prefab, Content, Objects, PrefabId).IsOk());
        RockSource = Rock.GetId();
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
    FString PrefabFile = FPath::Combine(Content, "Prefabs/Rock.asset");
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

    // A reference inside the prefab points into the instance; id-like text stays as it is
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

TEST_CASE("A new instance is drawn where its spawner puts it, and what moved in the last step is still drawn on its way")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Runner = World->CreateEntity("Runner");
    Runner.AddComponent<FTransformComponent>();
    World->FixedUpdate(0.1f);
    Runner.EditComponent<FTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    World->FixedUpdate(0.1f);

    // Spawned after the step, as from a game's OnUpdate, and placed at once
    const FVector Place(500.0f, 0.0f, 100.0f);
    const MEntity Rock = *Test.Library->Instantiate(*World, Test.PrefabId);
    Rock.EditComponent<FTransformComponent>().Local.Location = Place;
    World->Update(0.1f, 0.5f);
    const MEntity Crystal = MPrefabLibrary::GetInstanceEntities(Rock)[1];
    CHECK(Rock.GetComponent<FTransformComponent>().World.Location == Place);
    CHECK(Rock.ComputeDrawnTransform().Location == Place);
    CHECK(Crystal.ComputeDrawnTransform().Location == Place);
    CHECK(Runner.GetComponent<FTransformComponent>().PreviousWorld.Location == FVector::Zero());
    CHECK(Runner.ComputeDrawnTransform().Location == FVector(5.0f, 0.0f, 0.0f));
}

TEST_CASE("The entities of an instance are found by their ids as a search through the world finds them")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const MEntity Top = Source->CreateEntity("Hill");
    Top.SetId(FEntityId::New());
    Top.AddComponent<FTransformComponent>();
    REQUIRE(Test.Library->Instantiate(*Source, Test.PrefabId, Top).IsOk());
    REQUIRE(Test.Library->Instantiate(*Source, Test.PrefabId, Top).IsOk());
    TArray<FString> Objects;
    for (const MEntity Entity : FScene::GetObjectEntities(*Source))
    {
        Objects.Add(FScene::WriteObject(Entity, Test.Types, Test.Library));
    }
    const TResult<FAssetId> HillId = FScene::CreateFile(FAssetFile::GetPath(FPath::Combine(Test.Content, "Prefabs"), "Hill"), FWorldAssetTypes::Prefab, Test.Content, Objects);
    REQUIRE(HillId.IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = *Test.Library->Instantiate(*World, Test.PrefabId);
    const MEntity Hill = *Test.Library->Instantiate(*World, *HillId);
    const MEntity OtherHill = *Test.Library->Instantiate(*World, *HillId, Hill);
    const auto IsSame = [&Test](MEntity Root, int32 Count)
    {
        const TArray<MEntity> Found = Test.Library->FindInstanceEntities(Root);
        CHECK(Found.Num() == Count);
        CHECK(Found[0] == Root);
        CHECK(Found == MPrefabLibrary::GetInstanceEntities(Root));
    };
    IsSame(Rock, 2);
    IsSame(Hill, 5);
    IsSame(OtherHill, 5);

    // One of its entities is gone
    MPrefabLibrary::GetInstanceEntities(Rock)[1].Destroy();
    IsSame(Rock, 1);

    // A plain entity has none, and an instance whose prefab was never there is its root alone
    CHECK(Test.Library->FindInstanceEntities(World->CreateEntity("Plain")).IsEmpty());
    const MEntity Lost = World->CreateEntity("Lost");
    Lost.SetId(FEntityId::New());
    FPrefabLinkComponent Link;
    Link.Prefab = FAssetId::New();
    Link.Root = Lost.GetId();
    Lost.AddComponent(MoveTemp(Link));
    IsSame(Lost, 1);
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
    ReplaceObject(Test.Content, Test.PrefabFile, FScene::WriteObject(Source, Test.Types));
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

TEST_CASE("An untouched reference inside an instance is not saved, and follows the prefab to its new target")
{
    FPrefabTestContent Test(true);
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    const MEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    Changed.FindBehavior<MPrefabTestSpin>()->Around = FEntityRef::To(Untouched);
    const FString UntouchedText = FScene::WriteObject(Untouched, Test.Types, Test.Library);
    const FString ChangedText = FScene::WriteObject(Changed, Test.Types, Test.Library);
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    CHECK(ChangedText.Contains(FString::Format("[Components.PrefabTestSpin]\nAround = \"{}\"\n", Untouched.GetId().ToString())));

    // The prefab's rock turns around itself now
    const MEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.FindBehavior<MPrefabTestSpin>()->Around = FEntityRef::To(Source);
    ReplaceObject(Test.Content, Test.PrefabFile, FScene::WriteObject(Source, Test.Types));
    Test.Library->Forget();
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {UntouchedText, ChangedText};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].FindBehavior<MPrefabTestSpin>()->Around.Resolve(*Loaded) == (*Read)[0]);
    CHECK((*Read)[1].FindBehavior<MPrefabTestSpin>()->Around.Resolve(*Loaded) == (*Read)[0]);
    CHECK_FALSE(FScene::WriteObject((*Read)[0], Test.Types, Test.Library).Contains("[Components."));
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
    ReplaceObject(Test.Content, Test.PrefabFile, FScene::WriteObject(Source, Test.Types));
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
    const FString ClusterFile = FPath::Combine(Test.Content, "Prefabs/Cluster.asset");
    TArray<FString> ClusterObjects;
    for (const MEntity Object : FScene::GetObjectEntities(*Making))
    {
        ClusterObjects.Add(FScene::WriteObject(Object, Test.Types, Test.Library));
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    REQUIRE(FScene::CreateFile(ClusterFile, FWorldAssetTypes::Prefab, Test.Content, ClusterObjects, Meta.Id).IsOk());

    // The Arena scene: its settings, a plain entity and a Rock instance
    const FString ArenaFile = FPath::Combine(Test.Content, "Scenes/Arena.asset");
    const TUniquePtr<MWorld> Arena = MWorld::Create();
    const MEntity Settings = Arena->CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    Settings.AddComponent<FSceneSettingsComponent>();
    const MEntity Floor = Arena->CreateEntity("Floor");
    Floor.SetId(FEntityId::New());
    Floor.AddComponent<FTransformComponent>();
    (void)*Test.Library->Instantiate(*Arena, Test.PrefabId);
    TArray<FString> ArenaObjects;
    for (const MEntity Object : FScene::GetObjectEntities(*Arena))
    {
        ArenaObjects.Add(FScene::WriteObject(Object, Test.Types, Test.Library));
    }
    FAssetMeta ArenaMeta;
    ArenaMeta.Id = FAssetId::New();
    REQUIRE(FScene::CreateFile(ArenaFile, FWorldAssetTypes::Scene, Test.Content, ArenaObjects, ArenaMeta.Id).IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    // An instance of Cluster holds the rock and its crystal, all of them part of the Cluster instance
    const TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Placed = *Test.Library->Instantiate(*World, Meta.Id);
    const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Placed);
    REQUIRE(Members.Num() == 3);
    CHECK(Members[2].GetComponent<FPrefabLinkComponent>().Path == FString::Format("{}_{}", Members[1].GetComponent<FPrefabLinkComponent>().Path, Test.Library->GetPaths(Test.PrefabId)[1]));
    CHECK(Members[2].GetComponent<FSpriteComponent>().Tint == FColor::FromHex(0x0000FF));

    // The Rock prefab turns green on disk: the cluster's rock follows, its crystal stays
    const MEntity RockSource = Test.Library->FindPath(Test.PrefabId, "");
    RockSource.EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0x00FF00);
    ReplaceObject(Test.Content, Test.PrefabFile, FScene::WriteObject(RockSource, Test.Types));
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

TEST_CASE("The prefabs of a scene that are read ahead on the worker threads give what reading them one by one gives")
{
    FPrefabTestContent Test;
    MJobSystem Jobs(3);
    MSession Session;
    Session.Seed(*Test.Registry);
    Session.Seed(Test.Types);
    Session.Seed(Jobs);
    MPrefabLibrary& Library = Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
    Session.Start();

    // Twelve prefabs, each with the one before in it; the first holds the last, a rock and a prefab that is gone
    const auto MakeObject = [](FStringView Name, FEntityId Parent, FAssetId Prefab)
    {
        const FString ParentText = Parent.IsValid() ? Parent.ToString() : FString();
        const FString PrefabText = Prefab.IsValid() ? Prefab.ToString() : FString();
        return FString::Format("[Object]\nId = \"{}\"\nName = \"{}\"\nFormat = {}\nParent = \"{}\"\nPrefab = \"{}\"\n\n[Components.Transform]\n",
            FEntityId::New().ToString(), Name, FScene::FileFormat, ParentText, PrefabText);
    };
    const FAssetId Gone = FAssetId::New();
    TArray<FAssetId> Prefabs;
    for (int32 Index = 0; Index < 12; ++Index)
    {
        Prefabs.Add(FAssetId::New());
    }
    for (int32 Index = 0; Index < Prefabs.Num(); ++Index)
    {
        TArray<FString> Objects;
        Objects.Add(MakeObject(FString::Format("Root{}", Index), FEntityId(), FAssetId()));
        const FEntityId Root = FEntityId::Parse(FScene::GetObjectId(Objects[0])).GetValue();
        Objects.Add(MakeObject("Inner", Root, Index == 0 ? Prefabs.Last() : Prefabs[Index - 1]));
        if (Index == 0)
        {
            Objects.Add(MakeObject("Rock", Root, Test.PrefabId));
            Objects.Add(MakeObject("Gone", Root, Gone));
        }
        const FString File = FPath::Combine(Test.Content, FString::Format("Prefabs/P{}.asset", Index));
        REQUIRE(FScene::CreateFile(File, FWorldAssetTypes::Prefab, Test.Content, Objects, Prefabs[Index]).IsOk());
    }

    // One has two roots, so it cannot load
    const FAssetId Broken = FAssetId::New();
    const FString TwoRoots[] = {MakeObject("One", FEntityId(), Test.PrefabId), MakeObject("Two", FEntityId(), FAssetId())};
    REQUIRE(FScene::CreateFile(FPath::Combine(Test.Content, "Prefabs/Broken.asset"), FWorldAssetTypes::Prefab, Test.Content, TwoRoots, Broken).IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    TArray<FString> Objects;
    for (const FAssetId Prefab : {Prefabs[5], Prefabs[11], Broken, Gone, Prefabs[5], Test.PrefabId, FAssetId()})
    {
        Objects.Add(MakeObject("Placed", FEntityId(), Prefab));
    }
    const auto Read = [&Test, &Objects](MPrefabLibrary& From)
    {
        const TUniquePtr<MWorld> World = MWorld::Create();
        REQUIRE(FScene::ReadObjects(*World, Test.Types, Objects, &From).IsOk());
        TArray<FString> Texts;
        for (const MEntity Entity : World->GetAuthoredEntities())
        {
            Texts.Add(FScene::WriteEntity(Entity, Test.Types));
        }
        return Texts;
    };
    const TArray<FString> Expected = Read(*Test.Library);
    CHECK(Expected.Num() > 20);
    CHECK(Read(Library) == Expected);
    for (const FAssetId Prefab : {Prefabs[0], Prefabs[11], Broken, Gone})
    {
        CHECK(Library.GetProblem(Prefab) == Test.Library->GetProblem(Prefab));
    }
}

TEST_CASE("Forgetting the prefabs drops those that were read ahead for a scene that then did not load")
{
    FPrefabTestContent Test;
    MJobSystem Jobs(3);
    MSession Session;
    Session.Seed(*Test.Registry);
    Session.Seed(Test.Types);
    Session.Seed(Jobs);
    MPrefabLibrary& Library = Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
    Session.Start();

    // The first object stops the scene, so nothing takes the prefab of the second
    const TUniquePtr<MWorld> World = MWorld::Create();
    const TResult<MEntity> Rock = Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(Rock.IsOk());
    const FString Objects[] = {FString("[Object]\nId = 5\n"), FScene::WriteObject(*Rock, Test.Types, Test.Library)};
    const TUniquePtr<MWorld> Failed = MWorld::Create();
    CHECK_FALSE(Library.HasRead(Test.PrefabId));
    REQUIRE(FScene::ReadObjects(*Failed, Test.Types, Objects, &Library).IsError());
    CHECK(Library.HasRead(Test.PrefabId));

    const MEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.SetName("Boulder");
    ReplaceObject(Test.Content, Test.PrefabFile, FScene::WriteObject(Source, Test.Types));
    Library.Forget();
    CHECK(Library.FindPath(Test.PrefabId, "").GetName() == "Boulder");
}
