#include "Commands/Library/FPrefabCommands.h"
#include "MAuthoringTestProject.h"
#include "PrefabReferenceTestTypes.h"
#include "World/FEntityRef.h"

// A test project with the prefab Turret, which aims at its child Muzzle and also has the child Barrel
class MTurretTest final
{
public: // Functions
    /** Constructor */
    MTurretTest()
    {
        Project.Types.Register<FAimTestComponent>();
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const MEntity Turret = MAuthoringTestProject::AddSprite(*Source, "Turret", MAuthoringTestProject::Gray);
        const MEntity Muzzle = MAuthoringTestProject::AddSprite(*Source, "Muzzle", MAuthoringTestProject::Gray);
        const MEntity Barrel = MAuthoringTestProject::AddSprite(*Source, "Barrel", MAuthoringTestProject::Gray);
        REQUIRE(Muzzle.SetParent(Turret));
        REQUIRE(Barrel.SetParent(Turret));
        Turret.AddComponent<FAimTestComponent>().Target = FEntityRef::To(Muzzle);
        (void)Project.WritePrefab("Turret", *Source);
        Project.ReadContentAgain();
    }

    /** The child named Name of Root */
    [[nodiscard]] static MEntity GetChild(MEntity Root, FStringView Name)
    {
        for (const MEntity Child : Root.GetChildren())
        {
            if (Child.GetName() == Name)
            {
                return Child;
            }
        }
        return MEntity();
    }

    /** What Root aims at in its world */
    [[nodiscard]] static MEntity GetTarget(MEntity Root)
    {
        return Root.GetComponent<FAimTestComponent>().Target.Resolve(*Root.GetWorld());
    }

    /** Points Root at Target */
    static void Aim(MEntity Root, MEntity Target)
    {
        Root.EditComponent<FAimTestComponent>().Target = FEntityRef::To(Target);
    }

    /** What the instance Root changes, as Prefab Instances lists it */
    [[nodiscard]] TArray<FPrefabOverride> ListOverrides(MEntity Root) const
    {
        return FPrefabCommands::ListOverrides(Root, Project.Types, *Project.Library);
    }

public: // Variables
    /** The project */
    MAuthoringTestProject Project;
};

TEST_CASE("Open instances follow a reference that changes in their prefab, unless they changed it")
{
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const MEntity Untouched = Project.Place("Turret");
    const MEntity Changed = Project.Place("Turret");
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
    const MEntity Turret = Project.Place("Turret");
    const MEntity Muzzle = MTurretTest::GetChild(Turret, "Muzzle");
    const MEntity Barrel = MTurretTest::GetChild(Turret, "Barrel");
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
    const MEntity Other = Project.Place("Turret");
    MTurretTest::Aim(Turret, Barrel);
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{} --path=AimTest.Target", Turret.GetNumber())).IsOk());
    CHECK(MTurretTest::GetTarget(Turret) == Barrel);
    CHECK(Test.ListOverrides(Turret).IsEmpty());
    CHECK(MTurretTest::GetTarget(Other) == MTurretTest::GetChild(Other, "Barrel"));
    const MEntity Next = Project.Place("Turret");
    REQUIRE(MTurretTest::GetTarget(Next).IsValid());
    CHECK(MTurretTest::GetTarget(Next) == MTurretTest::GetChild(Next, "Barrel"));
}

TEST_CASE("What a scene hangs on the instances inside an unpacked prefab is still there when it opens again")
{
    // The prefab Ship holds a turret
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const MEntity Hull = MAuthoringTestProject::AddSprite(*Source, "Ship", MAuthoringTestProject::Gray);
    const FAssetId TurretId = Project.Registry->Resolve("Turret", FWorldAssetTypes::Prefab)->Id;
    REQUIRE(Project.Library->Instantiate(*Source, TurretId, Hull).IsOk());
    (void)Project.WritePrefab("Ship", *Source);
    Project.ReadContentAgain();

    // In the scene, a spark is a child of the turret's muzzle and a camera aims at the muzzle
    const MEntity Ship = Project.Place("Ship");
    const MEntity Turret = MTurretTest::GetChild(Ship, "Turret");
    const MEntity Muzzle = MTurretTest::GetChild(Turret, "Muzzle");
    const MEntity Spark = MAuthoringTestProject::AddSprite(*Project.World, "Spark", MAuthoringTestProject::Gray);
    REQUIRE(Spark.SetParent(Muzzle));
    const MEntity Camera = MAuthoringTestProject::AddSprite(*Project.World, "Camera", MAuthoringTestProject::Gray);
    Camera.AddComponent<FAimTestComponent>().Target = FEntityRef::To(Muzzle);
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
    const MEntity NewMuzzle = Project.World->FindEntity("Muzzle");
    REQUIRE(NewMuzzle.IsValid());
    CHECK(Project.World->FindEntity("Spark").GetParent() == NewMuzzle);
    CHECK(MTurretTest::GetTarget(Project.World->FindEntity("Camera")) == NewMuzzle);
    CHECK(MTurretTest::GetTarget(Project.World->FindEntity("Turret")) == NewMuzzle);
}

TEST_CASE("Open instances lose and gain the components that a saved prefab loses and gains, and keep what they added")
{
    MTurretTest Test;
    MAuthoringTestProject& Project = Test.Project;
    Project.Types.Register<MFollowTestHum>();
    Project.Types.Register<MFollowTestGlow>();
    Project.Types.Register<MFollowTestSway>();
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const MEntity Made = MAuthoringTestProject::AddSprite(*Source, "Lamp", MAuthoringTestProject::Gray);
    Made.AddComponent<FPointLightComponent>();
    Made.AddBehavior<MFollowTestHum>().Rate = 2.0f;
    Made.AddBehavior<MFollowTestGlow>().Rate = 3.0f;
    (void)Project.WritePrefab("Lamp", *Source);
    Project.ReadContentAgain();

    // The instance has its own place, changes its light, and adds a hum of its own
    const MEntity Placed = Project.Place("Lamp");
    const FEntityId Id = Placed.GetId();
    Placed.EditComponent<FTransformComponent>().Local.Location = FVector(100.0f, 0.0f, 0.0f);
    Placed.EditComponent<FPointLightComponent>().Range = 7.0f;
    Placed.AddBehavior<MFollowTestHum>().Rate = 5.0f;
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    CHECK(Project.ReadObject(Id).Contains("[Components.PointLight]"));

    // In its own tab, the prefab loses its place, its light and its hum, and gains an aim and a sway that runs before the glow
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Project.GetPrefabFile("Lamp")).IsOk());
    Project.Other = &Other;
    const MEntity Edited = OtherWorld->FindEntity("Lamp");
    Edited.RemoveComponent<FTransformComponent>();
    Edited.RemoveComponent<FPointLightComponent>();
    Edited.AddComponent<FAimTestComponent>().Range = 3.0f;
    Edited.RemoveBehavior(*Edited.FindBehavior<MFollowTestHum>());
    Edited.RemoveBehavior(*Edited.FindBehavior<MFollowTestGlow>());
    Edited.AddBehavior<MFollowTestSway>().Rate = 4.0f;
    Edited.AddBehavior<MFollowTestGlow>().Rate = 3.0f;
    REQUIRE(Project.Run("file.saveAll").IsOk());

    const auto CheckLamp = [&Project, Id]()
    {
        const MEntity Lamp = Project.World->FindById(Id);
        REQUIRE(Lamp.IsValid());
        REQUIRE(Lamp.HasComponent<FTransformComponent>());
        CHECK(Lamp.GetComponent<FTransformComponent>().Local.Location == FVector(100.0f, 0.0f, 0.0f));
        CHECK_FALSE(Lamp.HasComponent<FPointLightComponent>());
        REQUIRE(Lamp.HasComponent<FAimTestComponent>());
        CHECK(Lamp.GetComponent<FAimTestComponent>().Range == 3.0f);
        const TArray<MBehavior*> Behaviors = Lamp.GetBehaviors();
        REQUIRE(Behaviors.Num() == 3);
        CHECK(dynamic_cast<const MFollowTestSway*>(Behaviors[0]) != nullptr);
        CHECK(dynamic_cast<const MFollowTestGlow*>(Behaviors[1]) != nullptr);
        const MFollowTestHum* const Hum = dynamic_cast<const MFollowTestHum*>(Behaviors[2]);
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
    const MEntity Rock = Project.Place("Rock");
    const MEntity Other = Project.Place("Rock");
    REQUIRE(Project.Run(FString::Format("component.add --entity=#{} --component=AimTest", Rock.GetNumber())).IsOk());
    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Rock.GetNumber())).IsOk());
    CHECK(Other.HasComponent<FAimTestComponent>());
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK_FALSE(Other.HasComponent<FAimTestComponent>());
    CHECK(Rock.HasComponent<FAimTestComponent>());
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(Other.HasComponent<FAimTestComponent>());
}
