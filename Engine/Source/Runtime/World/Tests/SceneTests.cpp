#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"
#include "World/FEntityRef.h"
#include "Scenes/Library/FScene.h"

#include <doctest/doctest.h>

// A scene folder in a temporary directory, deleted at the end of the test
class FSceneTestFolder final
{
public: // Functions
    FSceneTestFolder()
        : Root(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()))), SceneFile(FPath::Combine(Root, "Scenes/Arena/Arena.scene"))
    {
        REQUIRE(FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(SceneFile)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(SceneFile, FScene::MakeSceneFileText()).IsOk());
    }

    ~FSceneTestFolder() { (void)FFileSystem::DeleteDirectoryRecursively(Root); }

    FSceneTestFolder(const FSceneTestFolder&) = delete;
    FSceneTestFolder& operator=(const FSceneTestFolder&) = delete;

    /** Writes the object file of each authored entity of World */
    void Save(MWorld& World, const MComponentRegistry& Types) const
    {
        for (const MEntity Entity : World.GetAuthoredEntities())
        {
            REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(SceneFile, Entity.GetId()), FScene::WriteObject(Entity, Types)).IsOk());
        }
    }

public: // Variables
    FString Root;
    FString SceneFile;
};

// A component that points at another entity
struct FSceneTestTarget final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;

    MPROPERTY(EditAnywhere)
    float Range = 10.0f;
};

TEST_CASE("Entities have lasting ids that the world finds, and references follow them")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Rock = World->CreateEntity("Rock");
    CHECK_FALSE(Rock.GetId().IsValid());
    CHECK(World->GetAuthoredEntities().IsEmpty());
    const FEntityId Id = FEntityId::New();
    Rock.SetId(Id);
    CHECK(Rock.GetId() == Id);
    CHECK(World->FindById(Id) == Rock);
    CHECK(World->GetAuthoredEntities().Num() == 1);
    CHECK(FEntityId::Parse(Id.ToString()).GetValue() == Id);

    const FEntityRef Reference = FEntityRef::To(Rock);
    CHECK(Reference.Resolve(*World) == Rock);
    Rock.Destroy();
    CHECK_FALSE(Reference.Resolve(*World).IsValid());
    CHECK_FALSE(FEntityRef().Resolve(*World).IsValid());
}

TEST_CASE("A scene saves each authored entity as its own file, and loads back to the same files, byte for byte")
{
    const FSceneTestFolder Folder;
    MComponentRegistry Types;
    Types.Register<FSceneTestTarget>();

    // A ship with a flame under it, and a turret that points at the ship
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Ship = World->CreateEntity("Ship");
    Ship.SetId(FEntityId::New());
    Ship.Add<FTransformComponent>({.Local = {{0.0f, 120.0f, 0.0f}, FQuat::Identity(), FVector::One()}});
    Ship.Add<FSpriteComponent>({.Size = {125.0f, 125.0f}, .Tint = FColor{255, 128, 0, 255}});
    const MEntity Flame = World->CreateEntity("Flame");
    Flame.SetId(FEntityId::New());
    Flame.Add<FTransformComponent>({.Local = {{-40.0f, 0.0f, 0.0f}, FQuat::Identity(), FVector::One()}});
    Flame.SetParent(Ship);
    Flame.SetFolder("Ships");
    const MEntity Turret = World->CreateEntity("Turret");
    Turret.SetId(FEntityId::New());
    Turret.Add<FSceneTestTarget>({.Target = FEntityRef::To(Ship)});
    const MEntity Spark = World->CreateEntity("Spark");
    Folder.Save(*World, Types);

    const FString ShipText = FScene::WriteObject(Ship, Types);
    CHECK(ShipText.StartsWith(FString::Format("[Object]\nId = \"{}\"\nName = \"Ship\"\nFormat = 1\n", Ship.GetId().ToString())));
    CHECK(ShipText.Contains("[Components.Transform]\nLocal.Location = [0.0, 120.0, 0.0]\n"));
    CHECK(ShipText.Contains("[Components.Sprite]\nSize = [125.0, 125.0]\nTint = \"#FF8000FF\"\n"));
    CHECK(FScene::WriteObject(Flame, Types).Contains(FString::Format("Parent = \"{}\"", Ship.GetId().ToString())));

    // Only the authored entities load, with their components, parents and references
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const TResult<int32> Count = FScene::Load(*Loaded, Types, Folder.SceneFile);
    REQUIRE(Count.IsOk());
    CHECK(*Count == 3);
    CHECK_FALSE(Loaded->Find(Spark.GetName()).IsValid());
    const MEntity LoadedShip = Loaded->FindById(Ship.GetId());
    const MEntity LoadedFlame = Loaded->FindById(Flame.GetId());
    REQUIRE(LoadedShip.IsValid());
    REQUIRE(LoadedFlame.IsValid());
    CHECK(LoadedShip.GetName() == "Ship");
    CHECK(LoadedFlame.GetParent() == LoadedShip);
    CHECK(LoadedFlame.GetFolder() == "Ships");
    CHECK(FScene::WriteObject(LoadedFlame, Types).Contains("Folder = \"Ships\""));
    CHECK(LoadedShip.Get<FSpriteComponent>().Tint == FColor{255, 128, 0, 255});
    CHECK_FALSE(LoadedFlame.Has<FSpriteComponent>());
    CHECK(Loaded->FindById(Turret.GetId()).Get<FSceneTestTarget>().Target.Resolve(*Loaded) == LoadedShip);

    // Saved again, every file is the same
    for (const MEntity Entity : Loaded->GetAuthoredEntities())
    {
        const TResult<FString> OnDisk = FFileSystem::ReadTextFile(FScene::GetObjectFile(Folder.SceneFile, Entity.GetId()));
        REQUIRE(OnDisk.IsOk());
        CHECK(FScene::WriteObject(Entity, Types) == *OnDisk);
    }

    CHECK(FScene::IsObjectFile(FScene::GetObjectFile(Folder.SceneFile, Ship.GetId())));
    CHECK_FALSE(FScene::IsObjectFile(Folder.SceneFile));
    CHECK(FScene::Load(*Loaded, Types, Folder.SceneFile).IsError());
    CHECK(FScene::Load(*Loaded, Types, FPath::Combine(Folder.Root, "Scenes/Missing/Missing.scene")).IsError());
}

TEST_CASE("Loading skips components that no type is registered for, and refuses what is not an object")
{
    MComponentRegistry Types;
    TUniquePtr<MWorld> World = MWorld::Create();
    const FString Id = FEntityId::New().ToString();
    const TArray<FString> Objects{FString::Format("[Object]\nId = \"{}\"\nName = \"Coin\"\nFormat = 1\n\n[Components.Health]\nHealth = 3.0\n\n[Components.Sprite]\n", Id)};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*World, Types, Objects);
    REQUIRE(Read.IsOk());
    REQUIRE(Read->Num() == 1);
    CHECK((*Read)[0].Has<FSpriteComponent>());
    CHECK((*Read)[0].GetName() == "Coin");

    const TArray<FString> Broken{FString("[Object]\nName = \"Nobody\"\n")};
    CHECK(FScene::ReadObjects(*World, Types, Broken).IsError());
    const TArray<FString> Newer{FString::Format("[Object]\nId = \"{}\"\nFormat = 9\n", FEntityId::New().ToString())};
    CHECK(FScene::ReadObjects(*World, Types, Newer).GetError().Message.Contains("newer"));
}
