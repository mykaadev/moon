#include "Authoring/Commands/Libraries/LPrefabCommandsLibrary.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAuthoringTestProject.h"
#include "PrefabReferenceTestTypes.h"
#include "World/Types/FEntityRef.h"

// A test project with the prefab Turret, which aims at its child Muzzle and also has the child Barrel
class MTurretTest final
{
public: // Functions
    /** Constructor */
    MTurretTest()
    {
        Project.Types.Register<CAimTestComponent>();
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const FEntity Turret = MAuthoringTestProject::AddSprite(*Source, "Turret", MAuthoringTestProject::Gray);
        const FEntity Muzzle = MAuthoringTestProject::AddSprite(*Source, "Muzzle", MAuthoringTestProject::Gray);
        const FEntity Barrel = MAuthoringTestProject::AddSprite(*Source, "Barrel", MAuthoringTestProject::Gray);
        REQUIRE(Muzzle.SetParent(Turret));
        REQUIRE(Barrel.SetParent(Turret));
        Turret.AddComponent<CAimTestComponent>().Target = FEntityRef::To(Muzzle);
        (void)Project.WritePrefab("Turret", *Source);
        Project.ReadContentAgain();
    }

    /** The child named Name of Root */
    [[nodiscard]] static FEntity GetChild(FEntity Root, FStringView Name)
    {
        for (const FEntity Child : Root.GetChildren())
        {
            if (Child.GetName() == Name)
            {
                return Child;
            }
        }
        return FEntity();
    }

    /** What Root aims at in its world */
    [[nodiscard]] static FEntity GetTarget(FEntity Root)
    {
        return Root.GetComponent<CAimTestComponent>().Target.Resolve(*Root.GetWorld());
    }

    /** Points Root at Target */
    static void Aim(FEntity Root, FEntity Target)
    {
        Root.EditComponent<CAimTestComponent>().Target = FEntityRef::To(Target);
    }

    /** What the instance Root changes, as Prefab Instances lists it */
    [[nodiscard]] TArray<FPrefabOverride> ListOverrides(FEntity Root) const
    {
        return LPrefabCommandsLibrary::ListOverrides(Root, Project.Types, *Project.Library);
    }

public: // Variables
    /** The project */
    MAuthoringTestProject Project;
};

TEST_CASE("Open instances follow a reference that changes in their prefab, unless they changed it")
{
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const FEntity Untouched = Project.Place("Turret");
    const FEntity Changed = Project.Place("Turret");
    MTurretTest::Aim(Changed, Changed);
    CHECK(Test.ListOverrides(Untouched).IsEmpty());
    REQUIRE(Test.ListOverrides(Changed).Num() == 1);
    CHECK(Test.ListOverrides(Changed)[0].Path == "AimTest.Target");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());

    // The prefab aims at its barrel now, saved in its own tab
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Project.GetPrefabFile("Turret")).IsOk());
    Project.Other = &Other;
    MTurretTest::Aim(OtherWorld->FindEntity("Turret"), OtherWorld->FindEntity("Barrel"));
    REQUIRE(Project.Run("file.saveAll").IsOk());
    CHECK(MTurretTest::GetTarget(Untouched) == MTurretTest::GetChild(Untouched, "Barrel"));
    CHECK(MTurretTest::GetTarget(Changed) == Changed);
    CHECK(Test.ListOverrides(Untouched).IsEmpty());
}

TEST_CASE("A reference that is reverted or reset names the instance's entity, and one that is applied the prefab's")
{
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const FEntity Turret = Project.Place("Turret");
    const FEntity Muzzle = MTurretTest::GetChild(Turret, "Muzzle");
    const FEntity Barrel = MTurretTest::GetChild(Turret, "Barrel");
    MTurretTest::Aim(Turret, Barrel);
    REQUIRE(Project.Run(FString::Format("prefab.revert --entity=#{} --path=AimTest.Target", Turret.GetNumber())).IsOk());
    CHECK(MTurretTest::GetTarget(Turret) == Muzzle);
    CHECK(Test.ListOverrides(Turret).IsEmpty());
    MTurretTest::Aim(Turret, Barrel);
    REQUIRE(Project.Run(FString::Format("component.reset --entity=#{} --component=AimTest", Turret.GetNumber())).IsOk());
    CHECK(MTurretTest::GetTarget(Turret) == Muzzle);
    MTurretTest::Aim(Turret, Barrel);
    REQUIRE(Project.Run(FString::Format("prefab.revert --entity=#{}", Turret.GetNumber())).IsOk());
    CHECK(MTurretTest::GetTarget(Turret) == Muzzle);

    // Applied alone, the instances that are there and the next one aim at their own barrels
    const FEntity Other = Project.Place("Turret");
    MTurretTest::Aim(Turret, Barrel);
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{} --path=AimTest.Target", Turret.GetNumber())).IsOk());
    CHECK(MTurretTest::GetTarget(Turret) == Barrel);
    CHECK(Test.ListOverrides(Turret).IsEmpty());
    CHECK(MTurretTest::GetTarget(Other) == MTurretTest::GetChild(Other, "Barrel"));
    const FEntity Next = Project.Place("Turret");
    REQUIRE(MTurretTest::GetTarget(Next).IsValid());
    CHECK(MTurretTest::GetTarget(Next) == MTurretTest::GetChild(Next, "Barrel"));
}

TEST_CASE("What a scene hangs on the instances inside an unpacked prefab is still there when it opens again")
{
    // The prefab Ship holds a turret
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Hull = MAuthoringTestProject::AddSprite(*Source, "Ship", MAuthoringTestProject::Gray);
    const FAssetId TurretId = Project.Registry->Resolve("Turret", FWorldAssetTypes::Prefab)->Id;
    REQUIRE(Project.Library->Instantiate(*Source, TurretId, Hull).IsOk());
    (void)Project.WritePrefab("Ship", *Source);
    Project.ReadContentAgain();

    // In the scene, a spark is a child of the turret's muzzle and a camera aims at the muzzle
    const FEntity Ship = Project.Place("Ship");
    const FEntity Turret = MTurretTest::GetChild(Ship, "Turret");
    const FEntity Muzzle = MTurretTest::GetChild(Turret, "Muzzle");
    const FEntity Spark = MAuthoringTestProject::AddSprite(*Project.World, "Spark", MAuthoringTestProject::Gray);
    REQUIRE(Spark.SetParent(Muzzle));
    const FEntity Camera = MAuthoringTestProject::AddSprite(*Project.World, "Camera", MAuthoringTestProject::Gray);
    Camera.AddComponent<CAimTestComponent>().Target = FEntityRef::To(Muzzle);
    const FEntityId OldId = Muzzle.GetId();

    REQUIRE(Project.Run(FString::Format("prefab.unpack --entity=#{}", Ship.GetNumber())).IsOk());
    CHECK(MTurretTest::GetTarget(Camera) == Muzzle);
    CHECK(MTurretTest::GetTarget(Turret) == Muzzle);
    CHECK(Test.ListOverrides(Turret).IsEmpty());
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(Muzzle.GetId() == OldId);
    CHECK(MTurretTest::GetTarget(Camera) == Muzzle);
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(MTurretTest::GetTarget(Camera) == Muzzle);

    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    Project.Reopen();
    const FEntity NewMuzzle = Project.World->FindEntity("Muzzle");
    REQUIRE(NewMuzzle.IsValid());
    CHECK(Project.World->FindEntity("Spark").GetParent() == NewMuzzle);
    CHECK(MTurretTest::GetTarget(Project.World->FindEntity("Camera")) == NewMuzzle);
    CHECK(MTurretTest::GetTarget(Project.World->FindEntity("Turret")) == NewMuzzle);
}

TEST_CASE("Open instances lose and gain the components that a saved prefab loses and gains, and keep what they added")
{
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    Project.Types.Register<BFollowTestHumBehavior>();
    Project.Types.Register<BFollowTestGlowBehavior>();
    Project.Types.Register<BFollowTestSwayBehavior>();
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Made = MAuthoringTestProject::AddSprite(*Source, "Lamp", MAuthoringTestProject::Gray);
    Made.AddComponent<CPointLightComponent>();
    Made.AddBehavior<BFollowTestHumBehavior>().Rate = 2.0f;
    Made.AddBehavior<BFollowTestGlowBehavior>().Rate = 3.0f;
    (void)Project.WritePrefab("Lamp", *Source);
    Project.ReadContentAgain();

    // The instance has its own place, changes its light, and adds a hum of its own
    const FEntity Placed = Project.Place("Lamp");
    const FEntityId Id = Placed.GetId();
    Placed.EditComponent<CTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);
    Placed.EditComponent<CPointLightComponent>().Range = 7.0f;
    Placed.AddBehavior<BFollowTestHumBehavior>().Rate = 5.0f;
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    CHECK(Project.ReadObject(Id).Contains("[Components.PointLight]"));

    // In its own tab, the prefab loses its place, its light and its hum, and gains an aim and a sway that runs before the glow
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Project.GetPrefabFile("Lamp")).IsOk());
    Project.Other = &Other;
    const FEntity Edited = OtherWorld->FindEntity("Lamp");
    Edited.RemoveComponent<CTransformComponent>();
    Edited.RemoveComponent<CPointLightComponent>();
    Edited.AddComponent<CAimTestComponent>().Range = 3.0f;
    Edited.RemoveBehavior(*Edited.FindBehavior<BFollowTestHumBehavior>());
    Edited.RemoveBehavior(*Edited.FindBehavior<BFollowTestGlowBehavior>());
    Edited.AddBehavior<BFollowTestSwayBehavior>().Rate = 4.0f;
    Edited.AddBehavior<BFollowTestGlowBehavior>().Rate = 3.0f;
    REQUIRE(Project.Run("file.saveAll").IsOk());

    const auto CheckLamp = [&Project, Id]()
    {
        const FEntity Lamp = Project.World->FindById(Id);
        REQUIRE(Lamp.IsValid());
        REQUIRE(Lamp.HasComponent<CTransformComponent>());
        CHECK(Lamp.GetComponent<CTransformComponent>().Local.Location == FVector(100.0f, 0.0f, 0.0f));
        CHECK_FALSE(Lamp.HasComponent<CPointLightComponent>());
        REQUIRE(Lamp.HasComponent<CAimTestComponent>());
        CHECK(Lamp.GetComponent<CAimTestComponent>().Range == 3.0f);
        const TArray<BBehavior*> Behaviors = Lamp.GetBehaviors();
        REQUIRE(Behaviors.Num() == 3);
        CHECK(dynamic_cast<const BFollowTestSwayBehavior*>(Behaviors[0]) != nullptr);
        CHECK(dynamic_cast<const BFollowTestGlowBehavior*>(Behaviors[1]) != nullptr);
        const BFollowTestHumBehavior* const Hum = dynamic_cast<const BFollowTestHumBehavior*>(Behaviors[2]);
        REQUIRE(Hum != nullptr);
        CHECK(Hum->Rate == 5.0f);
    };
    CheckLamp();

    // The scene does not take the light as its own
    REQUIRE(Project.Run("file.saveAll").IsOk());
    CHECK_FALSE(Project.ReadObject(Id).Contains("[Components.PointLight]"));
    Project.Reopen();
    CheckLamp();
}

TEST_CASE("A component that is applied to a prefab comes to its other instances, and undo takes it back")
{
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const FEntity Rock = Project.Place("Rock");
    const FEntity Other = Project.Place("Rock");
    REQUIRE(Project.Run(FString::Format("component.add --entity=#{} --component=AimTest", Rock.GetNumber())).IsOk());
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Rock.GetNumber())).IsOk());
    CHECK(Other.HasComponent<CAimTestComponent>());
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK_FALSE(Other.HasComponent<CAimTestComponent>());
    CHECK(Rock.HasComponent<CAimTestComponent>());
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(Other.HasComponent<CAimTestComponent>());
}
