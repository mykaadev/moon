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
