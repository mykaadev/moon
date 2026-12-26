#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "PrefabTestTypes.h"
#include "World/Objects/MSession.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FEntityRef.h"
#include "World/Types/FWorldAssetTypes.h"

#include <doctest/doctest.h>

// A content folder with the prefab Prefabs/Rock: a rock sprite that spins, with a crystal child
/** Puts Object in the entity folder of the scene or prefab file File, in the content folder Root, in place of the object with its id */
static void ReplaceObject(FStringView Root, FStringView File, FStringView Object)
{
    const FString Entities = LSceneLibrary::GetEntitiesDirectory(Root, LAssetFileLibrary::LoadMetaOf(File).Id);
    const TOptional<FEntityId> Id = FEntityId::Parse(LSceneLibrary::GetObjectId(Object));
    REQUIRE(Id.IsSet());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LSceneLibrary::GetEntityFile(Entities, *Id), LSceneLibrary::Tidy(Object)).IsOk());
}

class FPrefabTestContent final
{
public: // Functions
    /** The content; with bSpinAroundCrystal, the rock's spin names the crystal */
    explicit FPrefabTestContent(bool bSpinAroundCrystal = false)
    {
        // The prefab's objects, made in a world of their own and written as a scene's are
        Types.Register<BPrefabTestSpinBehavior>();
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const FEntity Rock = Source->CreateEntity("Rock");
        Rock.SetId(FEntityId::New());
        Rock.AddComponent<CTransformComponent>();
        CSpriteComponent RockSprite;
        RockSprite.Size = FVector2(64.0f, 64.0f);
        RockSprite.Tint = FColor::FromHex(0x808080);
        Rock.AddComponent(RockSprite);
        Rock.AddBehavior<BPrefabTestSpinBehavior>().Speed = 20.0f;
        const FEntity Crystal = Source->CreateEntity("Crystal");
        Crystal.SetId(FEntityId::New());
        Crystal.AddComponent<CTransformComponent>();
        Crystal.AddComponent<CSpriteComponent>().Size = FVector2(16.0f, 16.0f);
        REQUIRE(Crystal.SetParent(Rock));
        if (bSpinAroundCrystal)
        {
            Rock.FindBehavior<BPrefabTestSpinBehavior>()->Around = FEntityRef::To(Crystal);
            Rock.FindBehavior<BPrefabTestSpinBehavior>()->Note = Crystal.GetId().ToString();
        }
        CrystalSource = Crystal.GetId();
        const FString Objects[] = {LSceneLibrary::WriteObject(Rock, Types), LSceneLibrary::WriteObject(Crystal, Types)};
        REQUIRE(LSceneLibrary::CreateFile(PrefabFile, FWorldAssetTypes::Prefab, Content, Objects, PrefabId).IsOk());
        RockSource = Rock.GetId();
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().GetRegistry<MAssetTypeRegistry>());
        REQUIRE(Created.IsOk());
        Registry = Created.StealValue();
        Session.Seed(*Registry);
        Session.Seed(Types);
        Library = &Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
        Session.Start();
    }

    ~FPrefabTestContent() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Content); }

    FPrefabTestContent(const FPrefabTestContent&) = delete;
    FPrefabTestContent& operator=(const FPrefabTestContent&) = delete;

public: // Variables
    FString Content = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    FString PrefabFile = LPathLibrary::Combine(Content, "Prefabs/Rock.asset");
    FAssetId PrefabId = FAssetId::New();
    FEntityId RockSource;
    FEntityId CrystalSource;
    MComponentRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    MSession Session;
    SPrefabLibrarySubsystem* Library = nullptr;
};

TEST_CASE("A prefab instance has new ids, links to the prefab, and keeps its children")
{
    FPrefabTestContent Test(true);
    const TUniquePtr<MWorld> World = MWorld::Create();
    const TResult<FEntity> First = Test.Library->Instantiate(*World, Test.PrefabId);
    const TResult<FEntity> Second = Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(First.IsOk());
    REQUIRE(Second.IsOk());
    CHECK(World->GetEntityCount() == 4);
    CHECK(First->GetName() == "Rock");
    CHECK(First->GetId() != Second->GetId());
    CHECK(First->GetId() != Test.RockSource);
    CHECK(First->GetComponent<CPrefabLinkComponent>().Prefab == Test.PrefabId);
    CHECK(First->GetComponent<CPrefabLinkComponent>().Path.IsEmpty());
    CHECK(SPrefabLibrarySubsystem::GetInstanceEntities(*First).Num() == 2);
    const FEntity Crystal = SPrefabLibrarySubsystem::GetInstanceEntities(*First)[1];
    CHECK(Crystal.GetParent() == *First);
    CHECK(SPrefabLibrarySubsystem::FindInstanceRoot(Crystal) == *First);
    CHECK_FALSE(SPrefabLibrarySubsystem::IsSavedAsObject(Crystal));
    CHECK(Test.Library->Instantiate(*World, FAssetId::New()).IsError());

    // A reference inside the prefab points into the instance; id-like text stays as it is
    const BPrefabTestSpinBehavior* const Spin = First->FindBehavior<BPrefabTestSpinBehavior>();
    REQUIRE(Spin != nullptr);
    CHECK(Spin->Speed == 20.0f);
    CHECK(Spin->Around.Resolve(*World) == Crystal);
    CHECK(Spin->Note == Test.CrystalSource.ToString());
    CHECK(Test.Library->Instantiate(*World, Test.PrefabId, FEntity(), First->GetId()).IsError());

    // The same root id gives the same ids inside, so references to them hold each time a scene opens
    const TUniquePtr<MWorld> Again = MWorld::Create();
    const TResult<FEntity> Same = Test.Library->Instantiate(*Again, Test.PrefabId, FEntity(), First->GetId());
    REQUIRE(Same.IsOk());
    CHECK(SPrefabLibrarySubsystem::GetInstanceEntities(*Same)[1].GetId() == Crystal.GetId());
}

TEST_CASE("A new instance is drawn where its spawner puts it, and what moved in the last step is still drawn on its way")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Runner = World->CreateEntity("Runner");
    Runner.AddComponent<CTransformComponent>();
    World->FixedUpdate(0.1f);
    Runner.EditComponent<CTransformComponent>().Local.Location = FVector(10.0f, 0.0f, 0.0f);
    World->FixedUpdate(0.1f);

    // Spawned after the step, as from a game's OnUpdate, and placed at once
    const FVector Place(500.0f, 0.0f, 100.0f);
    const FEntity Rock = *Test.Library->Instantiate(*World, Test.PrefabId);
    Rock.EditComponent<CTransformComponent>().Local.Location = Place;
    World->Update(0.1f, 0.5f);
    const FEntity Crystal = SPrefabLibrarySubsystem::GetInstanceEntities(Rock)[1];
    CHECK(Rock.GetComponent<CTransformComponent>().World.Location == Place);
    CHECK(Rock.ComputeDrawnTransform().Location == Place);
    CHECK(Crystal.ComputeDrawnTransform().Location == Place);
    CHECK(Runner.GetComponent<CTransformComponent>().PreviousWorld.Location == FVector::Zero());
    CHECK(Runner.ComputeDrawnTransform().Location == FVector(5.0f, 0.0f, 0.0f));
}

TEST_CASE("The entities of an instance are found by their ids as a search through the world finds them")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Top = Source->CreateEntity("Hill");
    Top.SetId(FEntityId::New());
    Top.AddComponent<CTransformComponent>();
    REQUIRE(Test.Library->Instantiate(*Source, Test.PrefabId, Top).IsOk());
    REQUIRE(Test.Library->Instantiate(*Source, Test.PrefabId, Top).IsOk());
    TArray<FString> Objects;
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(*Source))
    {
        Objects.Add(LSceneLibrary::WriteObject(Entity, Test.Types, Test.Library));
    }
    const TResult<FAssetId> HillId = LSceneLibrary::CreateFile(LAssetFileLibrary::GetPath(LPathLibrary::Combine(Test.Content, "Prefabs"), "Hill"), FWorldAssetTypes::Prefab, Test.Content, Objects);
    REQUIRE(HillId.IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Rock = *Test.Library->Instantiate(*World, Test.PrefabId);
    const FEntity Hill = *Test.Library->Instantiate(*World, *HillId);
    const FEntity OtherHill = *Test.Library->Instantiate(*World, *HillId, Hill);
    const auto IsSame = [&Test](FEntity Root, int32 Count)
    {
        const TArray<FEntity> Found = Test.Library->FindInstanceEntities(Root);
        CHECK(Found.Num() == Count);
        CHECK(Found[0] == Root);
        CHECK(Found == SPrefabLibrarySubsystem::GetInstanceEntities(Root));
    };
    IsSame(Rock, 2);
    IsSame(Hill, 5);
    IsSame(OtherHill, 5);

    // One of its entities is gone
    SPrefabLibrarySubsystem::GetInstanceEntities(Rock)[1].Destroy();
    IsSame(Rock, 1);

    // A plain entity has none, and an instance whose prefab was never there is its root alone
    CHECK(Test.Library->FindInstanceEntities(World->CreateEntity("Plain")).IsEmpty());
    const FEntity Lost = World->CreateEntity("Lost");
    Lost.SetId(FEntityId::New());
    CPrefabLinkComponent Link;
    Link.Prefab = FAssetId::New();
    Link.Root = Lost.GetId();
    Lost.AddComponent(MoveTemp(Link));
    IsSame(Lost, 1);
}

TEST_CASE("A scene saves only an instance's differences, and a prefab change reaches the values it did not change")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    const FEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    Changed.EditComponent<CSpriteComponent>().Tint = FColor::FromHex(0xFF0000);
    Changed.EditComponent<CTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);

    // The untouched instance writes no component tables; the changed one writes its tint and place
    const FString UntouchedText = LSceneLibrary::WriteObject(Untouched, Test.Types, Test.Library);
    CHECK(UntouchedText.Contains(FString::Format("Prefab = \"{}\"", Test.PrefabId.ToString())));
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    const FString ChangedText = LSceneLibrary::WriteObject(Changed, Test.Types, Test.Library);
    CHECK(ChangedText.Contains("[Components.Sprite]\nTint = \"#FF0000FF\""));
    CHECK_FALSE(ChangedText.Contains("Size"));

    // The prefab's tint changes on disk; read back, only the untouched instance follows it
    const FEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.EditComponent<CSpriteComponent>().Tint = FColor::FromHex(0x00FF00);
    ReplaceObject(Test.Content, Test.PrefabFile, LSceneLibrary::WriteObject(Source, Test.Types));
    Test.Library->Forget();
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {ChangedText, UntouchedText};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].GetComponent<CSpriteComponent>().Tint == FColor::FromHex(0xFF0000));
    CHECK((*Read)[0].GetComponent<CSpriteComponent>().Size == FVector2(64.0f, 64.0f));
    CHECK((*Read)[0].GetComponent<CTransformComponent>().Local.Location.X == 100.0f);
    CHECK((*Read)[1].GetComponent<CSpriteComponent>().Tint == FColor::FromHex(0x00FF00));
    CHECK(SPrefabLibrarySubsystem::GetInstanceEntities((*Read)[1]).Num() == 2);
    CHECK(LSceneLibrary::WriteObject((*Read)[0], Test.Types, Test.Library) == ChangedText);
}

TEST_CASE("An untouched reference inside an instance is not saved, and follows the prefab to its new target")
{
    FPrefabTestContent Test(true);
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    const FEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    Changed.FindBehavior<BPrefabTestSpinBehavior>()->Around = FEntityRef::To(Untouched);
    const FString UntouchedText = LSceneLibrary::WriteObject(Untouched, Test.Types, Test.Library);
    const FString ChangedText = LSceneLibrary::WriteObject(Changed, Test.Types, Test.Library);
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    CHECK(ChangedText.Contains(FString::Format("[Components.PrefabTestSpin]\nAround = \"{}\"\n", Untouched.GetId().ToString())));

    // The prefab's rock turns around itself now
    const FEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.FindBehavior<BPrefabTestSpinBehavior>()->Around = FEntityRef::To(Source);
    ReplaceObject(Test.Content, Test.PrefabFile, LSceneLibrary::WriteObject(Source, Test.Types));
    Test.Library->Forget();
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {UntouchedText, ChangedText};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].FindBehavior<BPrefabTestSpinBehavior>()->Around.Resolve(*Loaded) == (*Read)[0]);
    CHECK((*Read)[1].FindBehavior<BPrefabTestSpinBehavior>()->Around.Resolve(*Loaded) == (*Read)[0]);
    CHECK_FALSE(LSceneLibrary::WriteObject((*Read)[0], Test.Types, Test.Library).Contains("[Components."));
}

TEST_CASE("An instance's behavior has the prefab's values, saves only what it changes, and follows the prefab in the rest")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Changed = *Test.Library->Instantiate(*World, Test.PrefabId);
    const FEntity Untouched = *Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(Changed.FindBehavior<BPrefabTestSpinBehavior>() != nullptr);
    CHECK(Changed.FindBehavior<BPrefabTestSpinBehavior>()->Speed == 20.0f);
    Changed.FindBehavior<BPrefabTestSpinBehavior>()->Speed = 30.0f;

    const FString UntouchedText = LSceneLibrary::WriteObject(Untouched, Test.Types, Test.Library);
    CHECK_FALSE(UntouchedText.Contains("[Components."));
    const FString ChangedText = LSceneLibrary::WriteObject(Changed, Test.Types, Test.Library);
    CHECK(ChangedText.Contains("[Components.PrefabTestSpin]\nSpeed = 30.0\n"));
    CHECK_FALSE(ChangedText.Contains("bEnabled"));

    // The prefab's speed changes on disk; read back, only the untouched instance follows it
    const FEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.FindBehavior<BPrefabTestSpinBehavior>()->Speed = 60.0f;
    ReplaceObject(Test.Content, Test.PrefabFile, LSceneLibrary::WriteObject(Source, Test.Types));
    Test.Library->Forget();
    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {ChangedText, UntouchedText};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    CHECK((*Read)[0].GetBehaviors().Num() == 1);
    CHECK((*Read)[0].FindBehavior<BPrefabTestSpinBehavior>()->Speed == 30.0f);
    CHECK((*Read)[1].FindBehavior<BPrefabTestSpinBehavior>()->Speed == 60.0f);

    // The instances' behaviors run in the world they were read into
    Loaded->FixedUpdate(1.0f);
    CHECK((*Read)[1].FindBehavior<BPrefabTestSpinBehavior>()->Angle == 60.0f);
}

TEST_CASE("What an instance changes on its other entities is saved by path, and read back onto the same ids")
{
    FPrefabTestContent Test;
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Rock = *Test.Library->Instantiate(*World, Test.PrefabId);
    const FEntity Crystal = SPrefabLibrarySubsystem::GetInstanceEntities(Rock)[1];
    const FString Path = Crystal.GetComponent<CPrefabLinkComponent>().Path;
    Crystal.SetName("Big Crystal");
    Crystal.SetActive(false);
    Crystal.EditComponent<CSpriteComponent>().Tint = FColor::FromHex(0xFF8040);

    const FString Text = LSceneLibrary::WriteObject(Rock, Test.Types, Test.Library);
    CHECK(Text.Contains(FString::Format("[Overrides.{}]\nName = \"Big Crystal\"\nbActive = false", Path)));
    CHECK(Text.Contains(FString::Format("[Overrides.{}.Components.Sprite]\nTint = \"#FF8040FF\"", Path)));
    CHECK_FALSE(Text.Contains("Size"));
    CHECK(LSceneLibrary::GetObjectEntities(*World).Num() == 1);

    const TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {Text};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Test.Types, Texts, Test.Library);
    REQUIRE(Read.IsOk());
    const FEntity ReadCrystal = Loaded->FindById(Crystal.GetId());
    REQUIRE(ReadCrystal.IsValid());
    CHECK(ReadCrystal.GetName() == "Big Crystal");
    CHECK_FALSE(ReadCrystal.IsActiveSelf());
    CHECK(ReadCrystal.GetComponent<CSpriteComponent>().Tint == FColor::FromHex(0xFF8040));
    CHECK(ReadCrystal.GetComponent<CSpriteComponent>().Size == FVector2(16.0f, 16.0f));
    CHECK(LSceneLibrary::WriteObject((*Read)[0], Test.Types, Test.Library) == Text);
}

TEST_CASE("Prefabs nest, a change to the inner prefab reaches through, and a scene places as an instance without its settings")
{
    FPrefabTestContent Test;

    // The prefab Cluster: a root with a Rock instance under it, whose crystal it changes
    const TUniquePtr<MWorld> Making = MWorld::Create();
    const FEntity Cluster = Making->CreateEntity("Cluster");
    Cluster.SetId(FEntityId::New());
    Cluster.AddComponent<CTransformComponent>();
    const FEntity Inner = *Test.Library->Instantiate(*Making, Test.PrefabId, Cluster);
    SPrefabLibrarySubsystem::GetInstanceEntities(Inner)[1].EditComponent<CSpriteComponent>().Tint = FColor::FromHex(0x0000FF);
    const FString ClusterFile = LPathLibrary::Combine(Test.Content, "Prefabs/Cluster.asset");
    TArray<FString> ClusterObjects;
    for (const FEntity Object : LSceneLibrary::GetObjectEntities(*Making))
    {
        ClusterObjects.Add(LSceneLibrary::WriteObject(Object, Test.Types, Test.Library));
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    REQUIRE(LSceneLibrary::CreateFile(ClusterFile, FWorldAssetTypes::Prefab, Test.Content, ClusterObjects, Meta.Id).IsOk());

    // The Arena scene: its settings, a plain entity and a Rock instance
    const FString ArenaFile = LPathLibrary::Combine(Test.Content, "Scenes/Arena.asset");
    const TUniquePtr<MWorld> Arena = MWorld::Create();
    const FEntity Settings = Arena->CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    Settings.AddComponent<CSceneSettingsComponent>();
    const FEntity Floor = Arena->CreateEntity("Floor");
    Floor.SetId(FEntityId::New());
    Floor.AddComponent<CTransformComponent>();
    (void)*Test.Library->Instantiate(*Arena, Test.PrefabId);
    TArray<FString> ArenaObjects;
    for (const FEntity Object : LSceneLibrary::GetObjectEntities(*Arena))
    {
        ArenaObjects.Add(LSceneLibrary::WriteObject(Object, Test.Types, Test.Library));
    }
    FAssetMeta ArenaMeta;
    ArenaMeta.Id = FAssetId::New();
    REQUIRE(LSceneLibrary::CreateFile(ArenaFile, FWorldAssetTypes::Scene, Test.Content, ArenaObjects, ArenaMeta.Id).IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    // An instance of Cluster holds the rock and its crystal, all of them part of the Cluster instance
    const TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Placed = *Test.Library->Instantiate(*World, Meta.Id);
    const TArray<FEntity> Members = SPrefabLibrarySubsystem::GetInstanceEntities(Placed);
    REQUIRE(Members.Num() == 3);
    CHECK(Members[2].GetComponent<CPrefabLinkComponent>().Path == FString::Format("{}_{}", Members[1].GetComponent<CPrefabLinkComponent>().Path, Test.Library->GetPaths(Test.PrefabId)[1]));
    CHECK(Members[2].GetComponent<CSpriteComponent>().Tint == FColor::FromHex(0x0000FF));

    // The Rock prefab turns green on disk: the cluster's rock follows, its crystal stays
    const FEntity RockSource = Test.Library->FindPath(Test.PrefabId, "");
    RockSource.EditComponent<CSpriteComponent>().Tint = FColor::FromHex(0x00FF00);
    ReplaceObject(Test.Content, Test.PrefabFile, LSceneLibrary::WriteObject(RockSource, Test.Types));
    Test.Library->Forget();
    const TUniquePtr<MWorld> Next = MWorld::Create();
    const TArray<FEntity> NextMembers = SPrefabLibrarySubsystem::GetInstanceEntities(*Test.Library->Instantiate(*Next, Meta.Id));
    CHECK(NextMembers[1].GetComponent<CSpriteComponent>().Tint == FColor::FromHex(0x00FF00));
    CHECK(NextMembers[2].GetComponent<CSpriteComponent>().Tint == FColor::FromHex(0x0000FF));

    // The scene as an instance: a root named after it, its entities under it, and no settings
    const TResult<FEntity> Scene = Test.Library->Instantiate(*Next, ArenaMeta.Id);
    REQUIRE(Scene.IsOk());
    CHECK(Scene->GetName() == "Arena");
    CHECK(Test.Library->IsScene(ArenaMeta.Id));
    CHECK(SPrefabLibrarySubsystem::GetInstanceEntities(*Scene).Num() == 4);
    CHECK_FALSE(LSceneLibrary::FindSettings(*Next).IsValid());
}

TEST_CASE("The prefabs of a scene that are read ahead on the worker threads give what reading them one by one gives")
{
    FPrefabTestContent Test;
    MJobSystem Jobs(3);
    MSession Session;
    Session.Seed(*Test.Registry);
    Session.Seed(Test.Types);
    Session.Seed(Jobs);
    SPrefabLibrarySubsystem& Library = Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
    Session.Start();

    // Twelve prefabs, each with the one before in it; the first holds the last, a rock and a prefab that is gone
    const auto MakeObject = [](FStringView Name, FEntityId Parent, FAssetId Prefab)
    {
        const FString ParentText = Parent.IsValid() ? Parent.ToString() : FString();
        const FString PrefabText = Prefab.IsValid() ? Prefab.ToString() : FString();
        return FString::Format("[Object]\nId = \"{}\"\nName = \"{}\"\nFormat = {}\nParent = \"{}\"\nPrefab = \"{}\"\n\n[Components.Transform]\n",
            FEntityId::New().ToString(), Name, LSceneLibrary::FileFormat, ParentText, PrefabText);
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
        const FEntityId Root = FEntityId::Parse(LSceneLibrary::GetObjectId(Objects[0])).GetValue();
        Objects.Add(MakeObject("Inner", Root, Index == 0 ? Prefabs.Last() : Prefabs[Index - 1]));
        if (Index == 0)
        {
            Objects.Add(MakeObject("Rock", Root, Test.PrefabId));
            Objects.Add(MakeObject("Gone", Root, Gone));
        }
        const FString File = LPathLibrary::Combine(Test.Content, FString::Format("Prefabs/P{}.asset", Index));
        REQUIRE(LSceneLibrary::CreateFile(File, FWorldAssetTypes::Prefab, Test.Content, Objects, Prefabs[Index]).IsOk());
    }

    // One has two roots, so it cannot load
    const FAssetId Broken = FAssetId::New();
    const FString TwoRoots[] = {MakeObject("One", FEntityId(), Test.PrefabId), MakeObject("Two", FEntityId(), FAssetId())};
    REQUIRE(LSceneLibrary::CreateFile(LPathLibrary::Combine(Test.Content, "Prefabs/Broken.asset"), FWorldAssetTypes::Prefab, Test.Content, TwoRoots, Broken).IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());

    TArray<FString> Objects;
    for (const FAssetId Prefab : {Prefabs[5], Prefabs[11], Broken, Gone, Prefabs[5], Test.PrefabId, FAssetId()})
    {
        Objects.Add(MakeObject("Placed", FEntityId(), Prefab));
    }
    const auto Read = [&Test, &Objects](SPrefabLibrarySubsystem& From)
    {
        const TUniquePtr<MWorld> World = MWorld::Create();
        REQUIRE(LSceneLibrary::ReadObjects(*World, Test.Types, Objects, &From).IsOk());
        TArray<FString> Texts;
        for (const FEntity Entity : World->GetAuthoredEntities())
        {
            Texts.Add(LSceneLibrary::WriteEntity(Entity, Test.Types));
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
    SPrefabLibrarySubsystem& Library = Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
    Session.Start();

    // The first object stops the scene, so nothing takes the prefab of the second
    const TUniquePtr<MWorld> World = MWorld::Create();
    const TResult<FEntity> Rock = Test.Library->Instantiate(*World, Test.PrefabId);
    REQUIRE(Rock.IsOk());
    const FString Objects[] = {FString("[Object]\nId = 5\n"), LSceneLibrary::WriteObject(*Rock, Test.Types, Test.Library)};
    const TUniquePtr<MWorld> Failed = MWorld::Create();
    CHECK_FALSE(Library.HasRead(Test.PrefabId));
    REQUIRE(LSceneLibrary::ReadObjects(*Failed, Test.Types, Objects, &Library).IsError());
    CHECK(Library.HasRead(Test.PrefabId));

    const FEntity Source = Test.Library->FindPath(Test.PrefabId, "");
    Source.SetName("Boulder");
    ReplaceObject(Test.Content, Test.PrefabFile, LSceneLibrary::WriteObject(Source, Test.Types));
    Library.Forget();
    CHECK(Library.FindPath(Test.PrefabId, "").GetName() == "Boulder");
}
