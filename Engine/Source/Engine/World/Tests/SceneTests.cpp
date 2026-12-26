#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FEntityRef.h"
#include "World/Types/FWorldAssetTypes.h"

#include "SceneTestTypes.h"
#include "World/Types/TBehaviorRef.h"

#include <doctest/doctest.h>

// A scene folder in a temporary directory, deleted at the end of the test
class FSceneTestFolder final
{
public: // Functions
    FSceneTestFolder()
        : Root(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()))), SceneFile(LPathLibrary::Combine(Root, "Scenes/Arena.asset"))
    {
        const TResult<FAssetId> Id = LSceneLibrary::CreateFile(SceneFile, FWorldAssetTypes::Scene, Root, TArrayView<const FString>());
        REQUIRE(Id.IsOk());
        Entities = LSceneLibrary::GetEntitiesDirectory(Root, *Id);
    }

    ~FSceneTestFolder() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Root); }

    FSceneTestFolder(const FSceneTestFolder&) = delete;
    FSceneTestFolder& operator=(const FSceneTestFolder&) = delete;

    /** Writes each authored entity of World into the scene's entity files */
    void Save(MWorld& World, const MComponentRegistry& Types) const
    {
        TArray<FString> Objects;
        for (const FEntity Entity : World.GetAuthoredEntities())
        {
            Objects.Add(LSceneLibrary::WriteObject(Entity, Types));
        }
        REQUIRE(LSceneLibrary::WriteObjects(Entities, Objects).IsOk());
    }

public: // Variables
    FString Root;
    FString SceneFile;
    FString Entities;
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

TEST_CASE("A scene saves each authored entity as its own file, and loads back to the same files, byte for byte")
{
    const FSceneTestFolder Folder;
    MComponentRegistry Types;
    Types.Register<FSceneTestTarget>();

    // A ship with a flame under it, and a turret that points at the ship
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Ship = World->CreateEntity("Ship");
    Ship.SetId(FEntityId::New());
    Ship.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 120.0f, 0.0f);
    CSpriteComponent ShipSprite;
    ShipSprite.Size = FVector2(125.0f, 125.0f);
    ShipSprite.Tint = FColor(255, 128, 0, 255);
    Ship.AddComponent(ShipSprite);
    const FEntity Flame = World->CreateEntity("Flame");
    Flame.SetId(FEntityId::New());
    Flame.AddComponent<CTransformComponent>().Local.Location = FVector(-40.0f, 0.0f, 0.0f);
    Flame.SetParent(Ship);
    Flame.SetFolder("Ships");
    const FEntity Turret = World->CreateEntity("Turret");
    Turret.SetId(FEntityId::New());
    Turret.AddComponent<FSceneTestTarget>().Target = FEntityRef::To(Ship);
    const FEntity Spark = World->CreateEntity("Spark");
    Folder.Save(*World, Types);

    const FString ShipText = LSceneLibrary::WriteObject(Ship, Types);
    CHECK(ShipText.StartsWith(FString::Format("[Object]\nId = \"{}\"\nName = \"Ship\"\nFormat = 1\n", Ship.GetId().ToString())));
    CHECK(ShipText.Contains("[Components.Transform]\nLocal.Location = [0.0, 120.0, 0.0]\n"));
    CHECK(ShipText.Contains("[Components.Sprite]\nSize = [125.0, 125.0]\nTint = \"#FF8000FF\"\n"));
    CHECK(LSceneLibrary::WriteObject(Flame, Types).Contains(FString::Format("Parent = \"{}\"", Ship.GetId().ToString())));

    // Only the authored entities load, with their components, parents and references
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const TResult<int32> Count = LSceneLibrary::Load(*Loaded, Types, Folder.Entities);
    REQUIRE(Count.IsOk());
    CHECK(*Count == 3);
    CHECK_FALSE(Loaded->FindEntity(Spark.GetName()).IsValid());
    const FEntity LoadedShip = Loaded->FindById(Ship.GetId());
    const FEntity LoadedFlame = Loaded->FindById(Flame.GetId());
    REQUIRE(LoadedShip.IsValid());
    REQUIRE(LoadedFlame.IsValid());
    CHECK(LoadedShip.GetName() == "Ship");
    CHECK(LoadedFlame.GetParent() == LoadedShip);
    CHECK(LoadedFlame.GetFolder() == "Ships");
    CHECK(LSceneLibrary::WriteObject(LoadedFlame, Types).Contains("Folder = \"Ships\""));
    CHECK(LoadedShip.GetComponent<CSpriteComponent>().Tint == FColor(255, 128, 0, 255));
    CHECK_FALSE(LoadedFlame.HasComponent<CSpriteComponent>());
    CHECK(Loaded->FindById(Turret.GetId()).GetComponent<FSceneTestTarget>().Target.Resolve(*Loaded) == LoadedShip);

    // Saved again, every object is the same
    const TResult<TArray<FString>> OnDisk = LSceneLibrary::ReadObjectTexts(Folder.Entities);
    REQUIRE(OnDisk.IsOk());
    for (const FEntity Entity : Loaded->GetAuthoredEntities())
    {
        CHECK(OnDisk->Contains(LSceneLibrary::Tidy(LSceneLibrary::WriteObject(Entity, Types))));
    }
    CHECK(LSceneLibrary::Load(*Loaded, Types, Folder.Entities).IsError());
    CHECK(*LSceneLibrary::Load(*Loaded, Types, LSceneLibrary::GetEntitiesDirectory(Folder.Root, FAssetId::New())) == 0);
}

TEST_CASE("Loading skips components that no type is registered for, and refuses what is not an object")
{
    MComponentRegistry Types;
    TUniquePtr<MWorld> World = MWorld::Create();
    const FString Id = FEntityId::New().ToString();
    const TArray<FString> Objects = {FString::Format("[Object]\nId = \"{}\"\nName = \"Coin\"\nFormat = 1\n\n[Components.Health]\nHealth = 3.0\n\n[Components.Sprite]\n", Id)};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*World, Types, Objects);
    REQUIRE(Read.IsOk());
    REQUIRE(Read->Num() == 1);
    CHECK((*Read)[0].HasComponent<CSpriteComponent>());
    CHECK((*Read)[0].GetName() == "Coin");

    const TArray<FString> Broken = {FString("[Object]\nName = \"Nobody\"\n")};
    CHECK(LSceneLibrary::ReadObjects(*World, Types, Broken).IsError());
    const TArray<FString> Newer = {FString::Format("[Object]\nId = \"{}\"\nFormat = 9\n", FEntityId::New().ToString())};
    CHECK(LSceneLibrary::ReadObjects(*World, Types, Newer).GetError().Message.Contains("newer"));
}

TEST_CASE("A scene saves an entity's behaviors with their variables, in the entity's order, and they run once loaded")
{
    MComponentRegistry Types;
    Types.Register<BSceneTestSpinnerBehavior>();
    Types.Register<BSceneTestBlinkerBehavior>();
    const FComponentType* const SpinnerType = Types.FindComponentType("BSceneTestSpinnerBehavior");
    REQUIRE(SpinnerType != nullptr);
    CHECK(SpinnerType->bBehavior);
    CHECK_FALSE(Types.FindComponentType("CTransformComponent")->bBehavior);
    CHECK(SpinnerType->Struct->DisplayName == "Scene Test Spinner");
    CHECK(SpinnerType->Struct->Properties[0].Name == "bEnabled");

    // A moon with a blinker that is off, then a spinner around the planet
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Planet = World->CreateEntity("Planet");
    Planet.SetId(FEntityId::New());
    const FEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddComponent<CTransformComponent>();
    BSceneTestBlinkerBehavior& Blinker = Moon.AddBehavior<BSceneTestBlinkerBehavior>();
    Blinker.Rate = 3.0f;
    Blinker.SetEnabled(false);
    BSceneTestSpinnerBehavior& Spinner = Moon.AddBehavior<BSceneTestSpinnerBehavior>();
    Spinner.Speed = 45.0f;
    Spinner.Around = FEntityRef::To(Planet);
    CHECK(SpinnerType->Find(Moon) == &Spinner);
    CHECK(SpinnerType->Find(Planet) == nullptr);

    const FString Text = LSceneLibrary::WriteObject(Moon, Types);
    CHECK(Text.Contains("[Components.SceneTestBlinker]\nbEnabled = false\nRate = 3.0\n"));
    CHECK(Text.Contains(FString::Format("[Components.SceneTestSpinner]\nSpeed = 45.0\nAround = \"{}\"\n", Planet.GetId().ToString())));
    CHECK(Text.Find("SceneTestBlinker") < Text.Find("SceneTestSpinner"));

    // Read into another world, as Play copies a scene: the same behaviors, in the same order
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {LSceneLibrary::WriteObject(Planet, Types), Text};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const FEntity LoadedMoon = (*Read)[1];
    REQUIRE(LoadedMoon.GetBehaviors().Num() == 2);
    BSceneTestBlinkerBehavior* const LoadedBlinker = dynamic_cast<BSceneTestBlinkerBehavior*>(LoadedMoon.GetBehaviors()[0]);
    BSceneTestSpinnerBehavior* const LoadedSpinner = LoadedMoon.FindBehavior<BSceneTestSpinnerBehavior>();
    REQUIRE(LoadedBlinker != nullptr);
    REQUIRE(LoadedSpinner != nullptr);
    CHECK_FALSE(LoadedBlinker->IsEnabled());
    CHECK(LoadedBlinker->Rate == 3.0f);
    CHECK(LoadedSpinner->Around.Resolve(*Loaded) == (*Read)[0]);
    CHECK(LoadedSpinner->Validations == 1);
    CHECK(LSceneLibrary::WriteObject(LoadedMoon, Types) == Text);

    // Stepped, the spinner runs and the blinker that is off does not start
    Loaded->FixedUpdate(1.0f);
    CHECK(LoadedSpinner->Angle == 45.0f);
    CHECK(LoadedBlinker->Starts == 0);

    // Removing it through its type takes it off the entity
    SpinnerType->Remove(LoadedMoon);
    CHECK(LoadedMoon.FindBehavior<BSceneTestSpinnerBehavior>() == nullptr);
    CHECK(LoadedMoon.GetBehaviors().Num() == 1);
}

TEST_CASE("Behaviors run in the order of the file, also when it is not that of their names")
{
    MComponentRegistry Types;
    Types.Register<BSceneTestSpinnerBehavior>();
    Types.Register<BSceneTestBlinkerBehavior>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddBehavior<BSceneTestSpinnerBehavior>().Speed = 10.0f;
    Moon.AddBehavior<BSceneTestBlinkerBehavior>();
    Moon.AddBehavior<BSceneTestSpinnerBehavior>().Speed = 20.0f;

    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {LSceneLibrary::WriteObject(Moon, Types)};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const TArray<BBehavior*> Behaviors = (*Read)[0].GetBehaviors();
    REQUIRE(Behaviors.Num() == 3);
    const BSceneTestSpinnerBehavior* const First = dynamic_cast<const BSceneTestSpinnerBehavior*>(Behaviors[0]);
    const BSceneTestSpinnerBehavior* const Last = dynamic_cast<const BSceneTestSpinnerBehavior*>(Behaviors[2]);
    REQUIRE(First != nullptr);
    REQUIRE(Last != nullptr);
    CHECK(First->Speed == 10.0f);
    CHECK(dynamic_cast<const BSceneTestBlinkerBehavior*>(Behaviors[1]) != nullptr);
    CHECK(Last->Speed == 20.0f);
    CHECK(LSceneLibrary::WriteObject((*Read)[0], Types) == Texts[0]);
}

TEST_CASE("A scene saves two behaviors of one type apart, and reads them back in their order")
{
    MComponentRegistry Types;
    Types.Register<BSceneTestSpinnerBehavior>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddBehavior<BSceneTestSpinnerBehavior>().Speed = 10.0f;
    Moon.AddBehavior<BSceneTestSpinnerBehavior>().Speed = 20.0f;

    const FString Text = LSceneLibrary::WriteObject(Moon, Types);
    CHECK(Text.Contains("[Components.SceneTestSpinner]\nSpeed = 10.0\n"));
    CHECK(Text.Contains("[Components.SceneTestSpinner-2]\nSpeed = 20.0\n"));

    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {Text};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const TArray<BBehavior*> Behaviors = (*Read)[0].GetBehaviors();
    REQUIRE(Behaviors.Num() == 2);
    CHECK(dynamic_cast<BSceneTestSpinnerBehavior*>(Behaviors[0])->Speed == 10.0f);
    CHECK(dynamic_cast<BSceneTestSpinnerBehavior*>(Behaviors[1])->Speed == 20.0f);
    CHECK(LSceneLibrary::WriteObject((*Read)[0], Types) == Text);
}

TEST_CASE("A behavior number too large for an index names no part")
{
    MComponentRegistry Types;
    Types.Register<BSceneTestSpinnerBehavior>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Moon = World->CreateEntity("Moon");
    Moon.AddBehavior<BSceneTestSpinnerBehavior>();
    CHECK(Types.FindPart(Moon, "SceneTestSpinner").IsSet());
    CHECK_FALSE(Types.FindPart(Moon, "SceneTestSpinner-4294967297").IsSet());
    CHECK_FALSE(Types.FindPart(Moon, "SceneTestSpinner-2147483649").IsSet());
}

TEST_CASE("A reference to a behavior is saved as its entity's id and finds the behavior again")
{
    MComponentRegistry Types;
    Types.Register<BSceneTestSpinnerBehavior>();
    Types.Register<BSceneTestTurretBehavior>();
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Moon = World->CreateEntity("Moon");
    Moon.SetId(FEntityId::New());
    Moon.AddBehavior<BSceneTestSpinnerBehavior>().Speed = 15.0f;
    const FEntity Base = World->CreateEntity("Base");
    Base.SetId(FEntityId::New());
    BSceneTestTurretBehavior& Turret = Base.AddBehavior<BSceneTestTurretBehavior>();
    Turret.Follows = TBehaviorRef<BSceneTestSpinnerBehavior>::To(Moon);
    REQUIRE(Turret.Follows.Resolve(*World) != nullptr);
    CHECK(Turret.Follows.Resolve(*World)->Speed == 15.0f);

    // Read into another world, it finds the spinner there, not the one it found before
    const FString Text = LSceneLibrary::WriteObject(Base, Types);
    CHECK(Text.Contains(FString::Format("Follows = \"{}\"", Moon.GetId().ToString())));
    TUniquePtr<MWorld> Loaded = MWorld::Create();
    const FString Texts[] = {LSceneLibrary::WriteObject(Moon, Types), Text};
    const TResult<TArray<FEntity>> Read = LSceneLibrary::ReadObjects(*Loaded, Types, Texts);
    REQUIRE(Read.IsOk());
    const BSceneTestTurretBehavior* const LoadedTurret = (*Read)[1].FindBehavior<BSceneTestTurretBehavior>();
    REQUIRE(LoadedTurret != nullptr);
    CHECK(LoadedTurret->Follows.Resolve(*Loaded) == (*Read)[0].FindBehavior<BSceneTestSpinnerBehavior>());

    // Once the spinner goes, it finds nothing
    Moon.RemoveBehavior(*Moon.FindBehavior<BSceneTestSpinnerBehavior>());
    CHECK(Turret.Follows.Resolve(*World) == nullptr);
    CHECK(Types.FindComponentType("BSceneTestTurretBehavior")->Struct->Properties[1].GetRequiredType != nullptr);
}
