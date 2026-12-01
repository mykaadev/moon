#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/EntityRef.h"
#include "World/Level.h"

#include <doctest/doctest.h>

// A level folder in a temporary directory, deleted at the end of the test
class FLevelTestFolder final
{
public: // Functions
    FLevelTestFolder()
        : Root(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()))), LevelFile(FPath::Combine(Root, "Levels/Arena/Arena.level"))
    {
        REQUIRE(FFileSystem::CreateDirectories(FLevel::GetObjectsDirectory(LevelFile)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(LevelFile, FLevel::MakeLevelFileText()).IsOk());
    }

    ~FLevelTestFolder() { (void)FFileSystem::DeleteDirectoryRecursively(Root); }

    FLevelTestFolder(const FLevelTestFolder&) = delete;
    FLevelTestFolder& operator=(const FLevelTestFolder&) = delete;

    /** Writes the object file of each authored entity of World */
    void Save(MWorld& World, const MComponentRegistry& Types) const
    {
        for (const FEntity Entity : World.GetAuthoredEntities())
        {
            REQUIRE(FFileSystem::WriteTextFile(FLevel::GetObjectFile(LevelFile, Entity.GetId()), FLevel::WriteObject(Entity, Types)).IsOk());
        }
    }

public: // Variables
    FString Root;
    FString LevelFile;
};

// A component that points at another entity
struct FLevelTestTarget final
{
    MPROPERTY(EditAnywhere)
    FEntityRef Target;

    MPROPERTY(EditAnywhere)
    float Range = 10.0f;
};

TEST_CASE("Entities have lasting ids that the world finds, and references follow them")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Rock = World->CreateEntity("Rock");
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

TEST_CASE("A level saves each authored entity as its own file, and loads back to the same files, byte for byte")
{
    const FLevelTestFolder Folder;
    MComponentRegistry Types;
    Types.Register<FLevelTestTarget>();

    // A ship with a flame under it, and a turret that points at the ship
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Ship = World->CreateEntity("Ship");
    Ship.SetId(FEntityId::New());
    Ship.Add<FTransformComponent>({.Local = {{0.0f, 120.0f, 0.0f}, FQuat::Identity(), FVector::One()}});
    Ship.Add<FSpriteComponent>({.Size = {125.0f, 125.0f}, .Tint = FColor{255, 128, 0, 255}});
    const FEntity Flame = World->CreateEntity("Flame");
    Flame.SetId(FEntityId::New());
    Flame.Add<FTransformComponent>({.Local = {{-40.0f, 0.0f, 0.0f}, FQuat::Identity(), FVector::One()}});
    Flame.SetParent(Ship);
    Flame.SetFolder("Ships");
    const FEntity Turret = World->CreateEntity("Turret");
    Turret.SetId(FEntityId::New());
    Turret.Add<FLevelTestTarget>({.Target = FEntityRef::To(Ship)});
    const FEntity Spark = World->CreateEntity("Spark");
    Folder.Save(*World, Types);

    const FString ShipText = FLevel::WriteObject(Ship, Types);
    CHECK(ShipText.StartsWith(FString::Format("[Object]\nId = \"{}\"\nName = \"Ship\"\nFormat = 1\n", Ship.GetId().ToString())));
    CHECK(ShipText.Contains("[Components.Transform]\nLocal.Location = [0.0, 120.0, 0.0]\n"));
    CHECK(ShipText.Contains("[Components.Sprite]\nSize = [125.0, 125.0]\nTint = \"#FF8000FF\"\n"));
    CHECK(FLevel::WriteObject(Flame, Types).Contains(FString::Format("Parent = \"{}\"", Ship.GetId().ToString())));

    // Only the authored entities load, with their components, parents and references
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const TResult<int32> Count = FLevel::Load(*Loaded, Types, Folder.LevelFile);
    REQUIRE(Count.IsOk());
    CHECK(*Count == 3);
    CHECK_FALSE(Loaded->Find(Spark.GetName()).IsValid());
    const FEntity LoadedShip = Loaded->FindById(Ship.GetId());
    const FEntity LoadedFlame = Loaded->FindById(Flame.GetId());
    REQUIRE(LoadedShip.IsValid());
    REQUIRE(LoadedFlame.IsValid());
    CHECK(LoadedShip.GetName() == "Ship");
    CHECK(LoadedFlame.GetParent() == LoadedShip);
    CHECK(LoadedFlame.GetFolder() == "Ships");
    CHECK(FLevel::WriteObject(LoadedFlame, Types).Contains("Folder = \"Ships\""));
    CHECK(LoadedShip.Get<FSpriteComponent>().Tint == FColor{255, 128, 0, 255});
    CHECK_FALSE(LoadedFlame.Has<FSpriteComponent>());
    CHECK(Loaded->FindById(Turret.GetId()).Get<FLevelTestTarget>().Target.Resolve(*Loaded) == LoadedShip);

    // Saved again, every file is the same
    for (const FEntity Entity : Loaded->GetAuthoredEntities())
    {
        const TResult<FString> OnDisk = FFileSystem::ReadTextFile(FLevel::GetObjectFile(Folder.LevelFile, Entity.GetId()));
        REQUIRE(OnDisk.IsOk());
        CHECK(FLevel::WriteObject(Entity, Types) == *OnDisk);
    }

    CHECK(FLevel::IsObjectFile(FLevel::GetObjectFile(Folder.LevelFile, Ship.GetId())));
    CHECK_FALSE(FLevel::IsObjectFile(Folder.LevelFile));
    CHECK(FLevel::Load(*Loaded, Types, Folder.LevelFile).IsError());
    CHECK(FLevel::Load(*Loaded, Types, FPath::Combine(Folder.Root, "Levels/Missing/Missing.level")).IsError());
}

TEST_CASE("Loading skips components that no type is registered for, and refuses what is not an object")
{
    MComponentRegistry Types;
    TUniquePtr<MWorld> World = MWorld::Create();
    const FString Id = FEntityId::New().ToString();
    const TArray<FString> Objects{FString::Format("[Object]\nId = \"{}\"\nName = \"Coin\"\nFormat = 1\n\n[Components.Health]\nHealth = 3.0\n\n[Components.Sprite]\n", Id)};
    const TResult<TArray<FEntity>> Read = FLevel::ReadObjects(*World, Types, Objects);
    REQUIRE(Read.IsOk());
    REQUIRE(Read->Num() == 1);
    CHECK((*Read)[0].Has<FSpriteComponent>());
    CHECK((*Read)[0].GetName() == "Coin");

    const TArray<FString> Broken{FString("[Object]\nName = \"Nobody\"\n")};
    CHECK(FLevel::ReadObjects(*World, Types, Broken).IsError());
    const TArray<FString> Newer{FString::Format("[Object]\nId = \"{}\"\nFormat = 9\n", FEntityId::New().ToString())};
    CHECK(FLevel::ReadObjects(*World, Types, Newer).GetError().Message.Contains("newer"));
}
