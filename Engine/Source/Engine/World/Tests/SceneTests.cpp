#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"
#include "World/FEntityRef.h"

#include "World/TBehaviorRef.h"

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

// A behavior that turns at a speed, around another entity
class MSceneTestSpinner final : public MBehavior
{
public: // Functions
    void OnFixedUpdate(float FixedDeltaTime) override { Angle += Speed * FixedDeltaTime; }
    void OnValidate() override { ++Validations; }

public: // Variables
    /** Degrees per second */
    MPROPERTY(EditAnywhere)
    float Speed = 90.0f;

    /** What it turns around */
    MPROPERTY(EditAnywhere)
    FEntityRef Around;

    /** How far it has turned, which is not saved */
    float Angle = 0.0f;

    /** How many times its values were checked */
    int32 Validations = 0;
};

// A behavior that blinks, and counts its starts
class MSceneTestBlinker final : public MBehavior
{
public: // Functions
    void OnStart() override { ++Starts; }

public: // Variables
    /** Blinks per second */
    MPROPERTY(EditAnywhere)
    float Rate = 1.0f;

    /** How many times OnStart ran */
    int32 Starts = 0;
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
    Ship.AddComponent<FTransformComponent>().Local.Location = FVector(0.0f, 120.0f, 0.0f);
    FSpriteComponent ShipSprite;
    ShipSprite.Size = FVector2(125.0f, 125.0f);
    ShipSprite.Tint = FColor(255, 128, 0, 255);
    Ship.AddComponent(ShipSprite);
    const MEntity Flame = World->CreateEntity("Flame");
    Flame.SetId(FEntityId::New());
    Flame.AddComponent<FTransformComponent>().Local.Location = FVector(-40.0f, 0.0f, 0.0f);
    Flame.SetParent(Ship);
    Flame.SetFolder("Ships");
    const MEntity Turret = World->CreateEntity("Turret");
    Turret.SetId(FEntityId::New());
    Turret.AddComponent<FSceneTestTarget>().Target = FEntityRef::To(Ship);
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
    CHECK_FALSE(Loaded->FindEntity(Spark.GetName()).IsValid());
    const MEntity LoadedShip = Loaded->FindById(Ship.GetId());
    const MEntity LoadedFlame = Loaded->FindById(Flame.GetId());
    REQUIRE(LoadedShip.IsValid());
    REQUIRE(LoadedFlame.IsValid());
    CHECK(LoadedShip.GetName() == "Ship");
    CHECK(LoadedFlame.GetParent() == LoadedShip);
    CHECK(LoadedFlame.GetFolder() == "Ships");
    CHECK(FScene::WriteObject(LoadedFlame, Types).Contains("Folder = \"Ships\""));
    CHECK(LoadedShip.GetComponent<FSpriteComponent>().Tint == FColor(255, 128, 0, 255));
    CHECK_FALSE(LoadedFlame.HasComponent<FSpriteComponent>());
    CHECK(Loaded->FindById(Turret.GetId()).GetComponent<FSceneTestTarget>().Target.Resolve(*Loaded) == LoadedShip);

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
    const TArray<FString> Objects = {FString::Format("[Object]\nId = \"{}\"\nName = \"Coin\"\nFormat = 1\n\n[Components.Health]\nHealth = 3.0\n\n[Components.Sprite]\n", Id)};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*World, Types, Objects);
    REQUIRE(Read.IsOk());
    REQUIRE(Read->Num() == 1);
    CHECK((*Read)[0].HasComponent<FSpriteComponent>());
    CHECK((*Read)[0].GetName() == "Coin");

    const TArray<FString> Broken = {FString("[Object]\nName = \"Nobody\"\n")};
    CHECK(FScene::ReadObjects(*World, Types, Broken).IsError());
    const TArray<FString> Newer = {FString::Format("[Object]\nId = \"{}\"\nFormat = 9\n", FEntityId::New().ToString())};
    CHECK(FScene::ReadObjects(*World, Types, Newer).GetError().Message.Contains("newer"));
}

TEST_CASE("A scene saves an entity's behaviors with their variables, in the entity's order, and they run once loaded")
{
    MComponentRegistry Types;
    Types.Register<MSceneTestSpinner>();
    Types.Register<MSceneTestBlinker>();
    const FComponentType* const SpinnerType = Types.FindComponentType("MSceneTestSpinner");
    REQUIRE(SpinnerType != nullptr);
    CHECK(SpinnerType->bBehavior);
    CHECK_FALSE(Types.FindComponentType("FTransformComponent")->bBehavior);
    CHECK(SpinnerType->Struct->DisplayName == "Scene Test Spinner");
    CHECK(SpinnerType->Struct->Properties[0].Name == "bEnabled");

    // A moon with a blinker that is off, then a spinner around the planet
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Planet = World->CreateEntity("Planet");
    Planet.SetId(FEntityId::New());
    const MEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddComponent<FTransformComponent>();
    MSceneTestBlinker& Blinker = Moon.AddBehavior<MSceneTestBlinker>();
    Blinker.Rate = 3.0f;
    Blinker.SetEnabled(false);
    MSceneTestSpinner& Spinner = Moon.AddBehavior<MSceneTestSpinner>();
    Spinner.Speed = 45.0f;
    Spinner.Around = FEntityRef::To(Planet);
    CHECK(SpinnerType->Find(Moon) == &Spinner);
    CHECK(SpinnerType->Find(Planet) == nullptr);

    const FString Text = FScene::WriteObject(Moon, Types);
    CHECK(Text.Contains("[Components.SceneTestBlinker]\nbEnabled = false\nRate = 3.0\n"));
    CHECK(Text.Contains(FString::Format("[Components.SceneTestSpinner]\nSpeed = 45.0\nAround = \"{}\"\n", Planet.GetId().ToString())));
    CHECK(Text.Find("SceneTestBlinker") < Text.Find("SceneTestSpinner"));

    // Read into another world, as Play copies a scene: the same behaviors, in the same order
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {FScene::WriteObject(Planet, Types), Text};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const MEntity LoadedMoon = (*Read)[1];
    REQUIRE(LoadedMoon.GetBehaviors().Num() == 2);
    MSceneTestBlinker* const LoadedBlinker = dynamic_cast<MSceneTestBlinker*>(LoadedMoon.GetBehaviors()[0]);
    MSceneTestSpinner* const LoadedSpinner = LoadedMoon.FindBehavior<MSceneTestSpinner>();
    REQUIRE(LoadedBlinker != nullptr);
    REQUIRE(LoadedSpinner != nullptr);
    CHECK_FALSE(LoadedBlinker->IsEnabled());
    CHECK(LoadedBlinker->Rate == 3.0f);
    CHECK(LoadedSpinner->Around.Resolve(*Loaded) == (*Read)[0]);
    CHECK(LoadedSpinner->Validations == 1);
    CHECK(FScene::WriteObject(LoadedMoon, Types) == Text);

    // Stepped, the spinner runs and the blinker that is off does not start
    Loaded->FixedUpdate(1.0f);
    CHECK(LoadedSpinner->Angle == 45.0f);
    CHECK(LoadedBlinker->Starts == 0);

    // Removing it through its type takes it off the entity
    SpinnerType->Remove(LoadedMoon);
    CHECK(LoadedMoon.FindBehavior<MSceneTestSpinner>() == nullptr);
    CHECK(LoadedMoon.GetBehaviors().Num() == 1);
}

TEST_CASE("A scene saves two behaviors of one type apart, and reads them back in their order")
{
    MComponentRegistry Types;
    Types.Register<MSceneTestSpinner>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddBehavior<MSceneTestSpinner>().Speed = 10.0f;
    Moon.AddBehavior<MSceneTestSpinner>().Speed = 20.0f;

    const FString Text = FScene::WriteObject(Moon, Types);
    CHECK(Text.Contains("[Components.SceneTestSpinner]\nSpeed = 10.0\n"));
    CHECK(Text.Contains("[Components.SceneTestSpinner-2]\nSpeed = 20.0\n"));

    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {Text};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const TArray<MBehavior*> Behaviors = (*Read)[0].GetBehaviors();
    REQUIRE(Behaviors.Num() == 2);
    CHECK(dynamic_cast<MSceneTestSpinner*>(Behaviors[0])->Speed == 10.0f);
    CHECK(dynamic_cast<MSceneTestSpinner*>(Behaviors[1])->Speed == 20.0f);
    CHECK(FScene::WriteObject((*Read)[0], Types) == Text);
}

TEST_CASE("A behavior number too large for an index names no part")
{
    MComponentRegistry Types;
    Types.Register<MSceneTestSpinner>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Moon = World->CreateEntity("Moon");
    Moon.AddBehavior<MSceneTestSpinner>();
    CHECK(Types.FindPart(Moon, "SceneTestSpinner").IsSet());
    CHECK_FALSE(Types.FindPart(Moon, "SceneTestSpinner-4294967297").IsSet());
    CHECK_FALSE(Types.FindPart(Moon, "SceneTestSpinner-2147483649").IsSet());
}

// A behavior that points at another entity's spinner
class MSceneTestTurret final : public MBehavior
{
public: // Variables
    /** The spinner it follows */
    MPROPERTY(EditAnywhere)
    TBehaviorRef<MSceneTestSpinner> Follows;
};

TEST_CASE("A reference to a behavior is saved as its entity's id and finds the behavior again")
{
    MComponentRegistry Types;
    Types.Register<MSceneTestSpinner>();
    Types.Register<MSceneTestTurret>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddBehavior<MSceneTestSpinner>().Speed = 15.0f;
    const MEntity Base = World->CreateEntity("Base");
    Base.SetId(FEntityId::New());
    MSceneTestTurret& Turret = Base.AddBehavior<MSceneTestTurret>();
    Turret.Follows = TBehaviorRef<MSceneTestSpinner>::To(Moon);
    REQUIRE(Turret.Follows.Resolve(*World) != nullptr);
    CHECK(Turret.Follows.Resolve(*World)->Speed == 15.0f);

    // Read into another world, it finds the spinner there, not the one it found before
    const FString Text = FScene::WriteObject(Base, Types);
    CHECK(Text.Contains(FString::Format("Follows = \"{}\"", Moon.GetId().ToString())));
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {FScene::WriteObject(Moon, Types), Text};
    const TResult<TArray<MEntity>> Read = FScene::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const MSceneTestTurret* const LoadedTurret = (*Read)[1].FindBehavior<MSceneTestTurret>();
    REQUIRE(LoadedTurret != nullptr);
    CHECK(LoadedTurret->Follows.Resolve(*Loaded) == (*Read)[0].FindBehavior<MSceneTestSpinner>());

    // Once the spinner goes, it finds nothing
    Moon.RemoveBehavior(*Moon.FindBehavior<MSceneTestSpinner>());
    CHECK(Turret.Follows.Resolve(*World) == nullptr);
    CHECK(Types.FindComponentType("MSceneTestTurret")->Struct->Properties[1].GetRequiredType != nullptr);
}
