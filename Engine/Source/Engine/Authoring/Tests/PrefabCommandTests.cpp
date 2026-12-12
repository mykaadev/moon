#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/Library/FSceneCommands.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Transactions/MTransactions.h"

#include "Assets/MAssetKinds.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "World/FEntityRef.h"
#include "World/FWorldAssetKinds.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

static constexpr FLogCategory LogPrefabCommandTests{"PrefabCommandTests"};

// A component that aims at another entity
struct FPrefabTestAim final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;
};

// A content folder with a scene document, the world's, scene's and prefab commands, as an editor has
class FPrefabCommandTest final
{
public: // Functions
    FPrefabCommandTest()
    {
        REQUIRE(FFileSystem::CreateDirectories(Content).IsOk());
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().Get<MAssetKinds>());
        REQUIRE(Created.IsOk());
        Registry = Created.StealValue();
        Session.Seed(*Registry);
        Session.Seed(Types);
        Prefabs = &Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
        Session.Start();
        Scene = MakeUnique<MSceneDocument>(Transactions, Types, Content, Prefabs);
        FWorldCommands::Register(Commands, {.Types = &Types, .Prefabs = Prefabs});
        FSceneCommands::Register(Commands,
            {.GetScene = [this]() -> MSceneDocument&
        {
            return *Scene;
        },
                .Assets = Registry.Get(),
                .OnSceneAdded = [this]()
        {
            REQUIRE(Registry->Rescan().IsOk());
        }});
        FPrefabCommands::Register(Commands,
            {
                .Prefabs = Prefabs,
                .Assets = Registry.Get(),
                .Types = &Types,
                .OnChanged = [this]()
        {
            REQUIRE(Registry->Rescan().IsOk());
        },
            });
    }

    ~FPrefabCommandTest() { (void)FFileSystem::DeleteDirectoryRecursively(Content); }

    FPrefabCommandTest(const FPrefabCommandTest&) = delete;
    FPrefabCommandTest& operator=(const FPrefabCommandTest&) = delete;

    /** Runs Line and checks that it worked */
    FCommandResult Run(FStringView Line)
    {
        TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        if (Result.IsError())
        {
            FLog::Error(LogPrefabCommandTests, "{}: {}", Line, Result.GetError().Message);
        }
        REQUIRE(Result.IsOk());
        return *Result;
    }

    /** Runs Line, which must work, and gives the entity it is about */
    MEntity RunEntity(FStringView Line)
    {
        return FWorldCommands::GetResultEntity(MTransactions::FromCommands(Commands).GetWorld(), Run(Line));
    }

    /** The error that Line gives */
    FString Fail(FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        REQUIRE(Result.IsError());
        return Result.GetError().Message;
    }

    /** The entity named Name */
    [[nodiscard]] MEntity Find(FStringView Name) const
    {
        const TResult<MEntity> Found = FWorldCommands::FindEntity(*World, Name);
        REQUIRE(Found.IsOk());
        return *Found;
    }

    /** Makes the prefab Rock: a grey sprite with a Crystal child */
    void MakeRock()
    {
        Run("entity.create --name=Rock --location=[40, 0, 0]");
        Run("component.add --entity=Rock --component=Sprite");
        Run("property.set --entity=Rock --path=Sprite.Tint --value=\"#808080FF\"");
        Run("entity.create --name=Crystal --parent=Rock");
        Run("prefab.create --entity=Rock");
    }

public: // Variables
    FString Content =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    TUniquePtr<MAssetRegistry> Registry;
    MSession Session;
    MPrefabLibrary* Prefabs = nullptr;
    TUniquePtr<MSceneDocument> Scene;
};

TEST_CASE("Making a prefab writes its files and makes the entities its first instance")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    const TResult<FAssetEntry> Prefab = Test.Registry->Resolve("Prefabs/Rock/Rock.prefab");
    REQUIRE(Prefab.IsOk());
    CHECK(Prefab->Kind == FWorldAssetKinds::Prefab);
    const MEntity Rock = Test.Find("Rock");
    CHECK(Rock.Get<FPrefabLinkComponent>().Prefab == Prefab->Id);
    CHECK(Test.Find("Crystal").Get<FPrefabLinkComponent>().Prefab == Prefab->Id);

    CHECK(Rock.Get<FTransformComponent>().Local.Location.X == 40.0f);

    // The prefab's root sits at the origin, so instances go where they are placed
    const MEntity Source = Test.Prefabs->FindPath(Prefab->Id, "");
    REQUIRE(Source.IsValid());
    CHECK(Source.Get<FTransformComponent>().Local.Location == FVector::Zero());
    CHECK(Source.Get<FSpriteComponent>().Tint == FColor::FromHex(0x808080));
    CHECK(Test.Fail("prefab.create --entity=Crystal --name=Other").Contains("inside the instance"));
    CHECK(Test.Fail("component.remove --entity=Rock --component=Sprite").Contains("comes from the prefab"));
    CHECK(Test.Fail("entity.delete --entities=Crystal").Contains("part of the instance"));

    // Undo brings the plain entities back; the prefab's files stay
    REQUIRE(Test.Transactions.Undo());
    CHECK_FALSE(Test.Find("Rock").Has<FPrefabLinkComponent>());
    CHECK_FALSE(Test.Find("Crystal").Has<FPrefabLinkComponent>());
    CHECK(FFileSystem::IsFile(Prefab->SourcePath));
}

TEST_CASE("Making a prefab keeps references from the rest of the scene to its entities, and undoes them")
{
    FPrefabCommandTest Test;
    Test.Types.Register<FPrefabTestAim>();
    Test.Run("entity.create --name=Rock");
    Test.Run("entity.create --name=Crystal --parent=Rock");
    const MEntity Turret = Test.RunEntity("entity.create --name=Turret");
    const FEntityId OldCrystal = Test.Find("Crystal").GetId();
    Turret.Add<FPrefabTestAim>({.Target = FEntityRef::To(Test.Find("Crystal"))});

    Test.Run("prefab.create --entity=Rock");
    const MEntity Crystal = Test.Find("Crystal");
    CHECK(Crystal.Has<FPrefabLinkComponent>());
    CHECK(Crystal.GetId() != OldCrystal);
    CHECK(Turret.Get<FPrefabTestAim>().Target.Resolve(*Test.World) == Crystal);

    REQUIRE(Test.Transactions.Undo());
    CHECK(Test.World->FindById(OldCrystal).IsValid());
    CHECK(Test.Find("Turret").Get<FPrefabTestAim>().Target.Id == OldCrystal);
}

TEST_CASE("Applying an instance reaches every other instance where it did not change the value")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    const MEntity Placed = Test.RunEntity("prefab.place --prefab=Prefabs/Rock --location=[300, 0, 0]");
    const MEntity Own = Test.RunEntity("prefab.place --prefab=Prefabs/Rock");
    CHECK(Placed.GetName() == "Rock 2");
    CHECK(Placed.Get<FTransformComponent>().Local.Location.X == 300.0f);
    CHECK(MPrefabLibrary::GetInstanceEntities(Placed).Num() == 2);
    Test.Run(FString::Format("property.set --entity=#{} --path=Sprite.Size --value=[10, 10]", Own.GetNumber()));

    // The first instance turns red and applies it; the others turn red too, and the own size stays
    Test.Run("property.set --entity=Rock --path=Sprite.Tint --value=\"#FF0000FF\"");
    CHECK(Test.Run("prefab.apply --entity=Rock").Message.Contains("follow it"));
    CHECK(Placed.Get<FSpriteComponent>().Tint == FColor::FromHex(0xFF0000));
    CHECK(Own.Get<FSpriteComponent>().Tint == FColor::FromHex(0xFF0000));
    CHECK(Own.Get<FSpriteComponent>().Size == FVector2{10.0f, 10.0f});
    CHECK(Placed.Get<FTransformComponent>().Local.Location.X == 300.0f);

    // Revert one value, then unpack
    Test.Run(FString::Format("prefab.revert --entity=#{} --path=Sprite.Size", Own.GetNumber()));
    CHECK(Own.Get<FSpriteComponent>().Size == FVector2{100.0f, 100.0f});
    Test.Run(FString::Format("prefab.unpack --entity=#{}", Own.GetNumber()));
    CHECK_FALSE(Own.Has<FPrefabLinkComponent>());
    CHECK(Test.Fail(FString::Format("prefab.apply --entity=#{}", Own.GetNumber())).Contains("not part of a prefab"));
}

TEST_CASE("Reverting and applying a child's place moves its world transform with it")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    const MEntity Placed = Test.RunEntity("prefab.place --prefab=Prefabs/Rock --location=[300, 0, 0]");
    const MEntity Child = Placed.FindChild("Crystal");
    REQUIRE(Child.IsValid());
    const FString Reference = FString::Format("#{}", Child.GetNumber());

    Test.Run(FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[0, 50, 0]", Reference));
    CHECK(Child.Get<FTransformComponent>().World.Location == FVector{300.0f, 50.0f, 0.0f});
    Test.Run(FString::Format("prefab.revert --entity={} --path=Transform.Local.Location", Reference));
    CHECK(Child.Get<FTransformComponent>().World.Location == FVector{300.0f, 0.0f, 0.0f});

    Test.Run(FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[0, 70, 0]", Reference));
    Test.Run(FString::Format("prefab.revert --entity={}", Reference));
    CHECK(Child.Get<FTransformComponent>().World.Location == FVector{300.0f, 0.0f, 0.0f});

    // Applied, the other instance's child follows it
    Test.Run(FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[0, 20, 0]", Reference));
    Test.Run(FString::Format("prefab.apply --entity={}", Reference));
    CHECK(Test.Find("Rock").FindChild("Crystal").Get<FTransformComponent>().World.Location
        == FVector{40.0f, 20.0f, 0.0f});
    CHECK(!Test.World->FindStaleTransform().IsValid());
}

TEST_CASE("A scene saves an instance as differences from its prefab, and opens it again")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    const MEntity Placed = Test.RunEntity("prefab.place --prefab=Prefabs/Rock --location=[300, 0, 0]");
    Test.Run("scene.saveAs --name=Field");
    const FString Text = *FFileSystem::ReadTextFile(FScene::GetObjectFile(Test.Scene->GetSceneFile(), Placed.GetId()));
    CHECK(Text.Contains("Prefab = \""));
    CHECK(Text.Contains("Local.Location = [300.0, 0.0, 0.0]"));
    CHECK_FALSE(Text.Contains("[Components.Sprite]"));
    const FEntityId CrystalId = MPrefabLibrary::GetInstanceEntities(Placed)[1].GetId();
    CHECK_FALSE(FFileSystem::IsFile(FScene::GetObjectFile(Test.Scene->GetSceneFile(), CrystalId)));

    Test.Run("scene.open --scene=Scenes/Field");
    const MEntity Opened = Test.Find("Rock 2");
    CHECK(Opened.Get<FSpriteComponent>().Tint == FColor::FromHex(0x808080));
    CHECK(Opened.Get<FTransformComponent>().Local.Location.X == 300.0f);
    CHECK(MPrefabLibrary::GetInstanceEntities(Opened).Num() == 2);
    CHECK(MPrefabLibrary::GetInstanceEntities(Opened)[1].GetId() == CrystalId);
    CHECK(Test.Scene->GetUnsavedCount() == 0);

    // Changing an entity inside the instance makes the instance's root unsaved
    Test.Run(FString::Format(
        "entity.rename --entity=#{} --name=Shard", MPrefabLibrary::GetInstanceEntities(Opened)[1].GetNumber()));
    CHECK(Test.Scene->GetUnsavedCount() == 1);
    CHECK(Test.Scene->IsUnsaved(MPrefabLibrary::GetInstanceEntities(Opened)[1]));
}

TEST_CASE("Duplicating and pasting an instance make new instances with their own ids")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    Test.Run(FString::Format("entity.rename --entity=#{} --name=Shard",
        MPrefabLibrary::GetInstanceEntities(Test.Find("Rock"))[1].GetNumber()));
    const MEntity Copy = Test.RunEntity("entity.duplicate --entity=Rock");
    const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Copy);
    REQUIRE(Members.Num() == 2);
    CHECK(Copy.GetId() != Test.Find("Rock").GetId());
    CHECK(Members[1].GetParent() == Copy);
    CHECK(Members[1].GetName() == "Shard");

    Test.Run("edit.copy --entities=Rock");
    const MEntity Pasted = Test.RunEntity("edit.paste");
    CHECK(MPrefabLibrary::GetInstanceEntities(Pasted).Num() == 2);
    CHECK(Pasted.GetId() != Copy.GetId());
    CHECK(Test.World->GetAuthoredEntities().Num() == 6);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Test.World->GetAuthoredEntities().Num() == 4);
}

TEST_CASE(
    "Prefabs nest, a variant starts from an instance, unpacking goes one level, and a scene places as an instance")
{
    FPrefabCommandTest Test;
    Test.MakeRock();

    // Cluster holds an instance of Rock
    Test.Run("entity.create --name=Cluster");
    Test.Run("prefab.place --prefab=Prefabs/Rock --parent=Cluster --location=[50, 0, 0]");
    Test.Run("prefab.create --entity=Cluster");
    const MEntity Cluster = Test.Find("Cluster");
    const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Cluster);
    REQUIRE(Members.Num() == 3);
    CHECK(Members[1].GetName() == "Rock 2");
    CHECK(Members[1].Get<FPrefabLinkComponent>().Root == Cluster.GetId());

    // Rock turns blue and is applied: the rock inside the cluster follows
    Test.Run("property.set --entity=Rock --path=Sprite.Tint --value=\"#0000FFFF\"");
    Test.Run("prefab.apply --entity=Rock");
    CHECK(Members[1].Get<FSpriteComponent>().Tint == FColor::FromHex(0x0000FF));
    CHECK(Test.Fail(FString::Format("entity.delete --entities=#{}", Members[2].GetNumber()))
            .Contains("part of the instance 'Cluster'"));

    // A variant of Rock: its root is an instance of Rock, so it follows Rock where it did not change a value
    Test.Run("property.set --entity=Rock --path=Sprite.Size --value=[20, 20]");
    Test.Run("prefab.create --entity=Rock --name=SmallRock");
    const MEntity Small = Test.RunEntity("prefab.place --prefab=Prefabs/SmallRock");
    CHECK(Small.Get<FSpriteComponent>().Size == FVector2{20.0f, 20.0f});
    CHECK(Small.Get<FSpriteComponent>().Tint == FColor::FromHex(0x0000FF));
    CHECK(MPrefabLibrary::GetInstanceEntities(Small).Num() == 2);

    // Unpacking the cluster leaves its rock an instance of Rock
    Test.Run("prefab.unpack --entity=Cluster");
    CHECK_FALSE(Cluster.Has<FPrefabLinkComponent>());
    CHECK(MPrefabLibrary::FindInstanceRoot(Members[2]) == Members[1]);
    CHECK(MPrefabLibrary::GetInstanceEntities(Members[1]).Num() == 2);

    // The scene as an instance in another scene, saved and opened again
    Test.Run("scene.saveAs --name=Field");
    Test.Run("scene.new");
    const MEntity Field = Test.RunEntity("prefab.place --prefab=Scenes/Field");
    CHECK(Field.GetName() == "Field");
    const int32 Count = MPrefabLibrary::GetInstanceEntities(Field).Num();
    CHECK(Count > 5);
    Test.Run("scene.saveAs --name=World");
    Test.Run("scene.open --scene=Scenes/World");
    CHECK(MPrefabLibrary::GetInstanceEntities(Test.Find("Field")).Num() == Count);
    CHECK(Test.Fail("prefab.apply --entity=Field").Contains("instance of a scene"));
}

TEST_CASE("A prefab opens as a document, changes through the same commands as a scene, and saves as a prefab")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    Test.Run("prefab.edit --prefab=Prefabs/Rock --discard");
    CHECK(Test.Scene->IsPrefab());
    CHECK_FALSE(Test.Scene->GetSettings().IsValid());
    CHECK(Test.Scene->GetName() == "Rock");

    Test.Run("property.set --entity=Rock --path=Sprite.Tint --value=\"#20A040FF\"");
    CHECK(Test.Scene->GetUnsavedCount() == 1);
    Test.Run("file.saveAll");
    CHECK(Test.Scene->GetUnsavedCount() == 0);

    // The file stays a prefab, and a new instance takes the saved value
    const TResult<FString> Header =
        FFileSystem::ReadTextFile(MSceneDocument::GetPrefabFile(Test.Content, "Prefabs/Rock"));
    REQUIRE(Header.IsOk());
    CHECK(Header->Contains("[Prefab]"));
    Test.Run("scene.new --discard");
    Test.Run("prefab.place --prefab=Prefabs/Rock");
    CHECK(Test.Find("Rock").Get<FSpriteComponent>().Tint == FColor::FromHex(0x20A040));
    CHECK(Test.Fail("prefab.edit --prefab=Prefabs/Missing").Contains("No prefab is named"));
}

TEST_CASE("A prefab whose file has another name than its folder opens by that name")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    const FString Folder = FPath::Combine(Test.Content, "Prefabs/Rock");
    REQUIRE(FFileSystem::Move(FPath::Combine(Folder, "Rock.prefab"), FPath::Combine(Folder, "Boulder.prefab")).IsOk());
    REQUIRE(FFileSystem::Move(FPath::Combine(Folder, "Rock.prefab.meta"), FPath::Combine(Folder, "Boulder.prefab.meta"))
            .IsOk());
    REQUIRE(Test.Registry->Rescan().IsOk());
    CHECK(Test.Run("prefab.edit Boulder --discard").Message.Contains("Editing the prefab Boulder"));
    CHECK(Test.Scene->IsPrefab());
    CHECK(Test.Scene->GetReference() == "Prefabs/Rock");
}

TEST_CASE("Saving a prefab in a document of its own makes the scene's instances follow, keeping their own changes")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    Test.Run("prefab.place --prefab=Prefabs/Rock");
    const MEntity Own = Test.Find("Rock 2");
    Own.Edit<FTransformComponent>().Local.Location = {500.0f, 0.0f, 0.0f};
    Own.Edit<FSpriteComponent>().DrawOrder = 7;

    // A second document, as an editor's prefab tab has, with a world and history of its own
    TUniquePtr<MWorld> PrefabWorld = MWorld::Create();
    MTransactions PrefabTransactions(*PrefabWorld, Test.Types);
    MSceneDocument Prefab(PrefabTransactions, Test.Types, Test.Content, Test.Prefabs);
    REQUIRE(Prefab.Open(MSceneDocument::GetPrefabFile(Test.Content, "Prefabs/Rock")).IsOk());
    REQUIRE(Prefab.IsPrefab());
    const TResult<MEntity> Root = FWorldCommands::FindEntity(*PrefabWorld, "Rock");
    REQUIRE(Root.IsOk());
    Root->Edit<FSpriteComponent>().Tint = FColor::FromHex(0x3060C0);

    const TResult<int32> Saved =
        FPrefabCommands::FollowPrefabs(*Test.World, Test.Types, *Test.Prefabs, [&Prefab]()
    {
        return Prefab.Save();
    });
    REQUIRE(Saved.IsOk());
    CHECK(*Saved >= 1);
    CHECK(Test.Find("Rock").Get<FSpriteComponent>().Tint == FColor::FromHex(0x3060C0));
    CHECK(Own.Get<FSpriteComponent>().Tint == FColor::FromHex(0x3060C0));
    CHECK(Own.Get<FSpriteComponent>().DrawOrder == 7);
    CHECK(Own.Get<FTransformComponent>().Local.Location.X == 500.0f);
}

TEST_CASE("An instance lists what it holds differently from its prefab, and each value reverts or applies on its own")
{
    FPrefabCommandTest Test;
    Test.MakeRock();
    const MEntity Own = Test.RunEntity("prefab.place --prefab=Prefabs/Rock --location=[300, 0, 0]");
    const MEntity Other = Test.RunEntity("prefab.place --prefab=Prefabs/Rock");
    CHECK(FPrefabCommands::ListOverrides(Own, Test.Types, *Test.Prefabs).IsEmpty());

    Own.Edit<FSpriteComponent>().DrawOrder = 9;
    Own.Edit<FSpriteComponent>().Tint = FColor::FromHex(0x102030);
    const MEntity Crystal = Own.FindChild("Crystal");
    Crystal.SetName("Shard");
    const TArray<FPrefabOverride> Overrides = FPrefabCommands::ListOverrides(Own, Test.Types, *Test.Prefabs);
    REQUIRE(Overrides.Num() == 3);
    CHECK(Overrides[0].Path == "Sprite.Tint");
    CHECK(Overrides[1].Path == "Sprite.DrawOrder");
    CHECK(Overrides[1].InstanceValue == "9");
    CHECK(Overrides[2].Path == "Name");
    CHECK(Overrides[2].Entity == Crystal);
    CHECK(Overrides[2].PrefabValue == "Crystal");

    // One value back to the prefab's, the others kept
    Test.Run(FString::Format("prefab.revert --entity={} --path=Name", FWorldCommands::GetReference(Crystal)));
    CHECK(Crystal.GetName() == "Crystal");
    Test.Run(FString::Format("prefab.revert --entity={} --path=Sprite.Tint", FWorldCommands::GetReference(Own)));
    CHECK(FPrefabCommands::ListOverrides(Own, Test.Types, *Test.Prefabs).Num() == 1);

    // One value into the prefab: the other instance follows, and the instance no longer differs
    Test.Run(FString::Format("prefab.apply --entity={} --path=Sprite.DrawOrder", FWorldCommands::GetReference(Own)));
    CHECK(Other.Get<FSpriteComponent>().DrawOrder == 9);
    CHECK(FPrefabCommands::ListOverrides(Own, Test.Types, *Test.Prefabs).IsEmpty());
    CHECK(Own.Get<FTransformComponent>().Local.Location.X == 300.0f);
}
