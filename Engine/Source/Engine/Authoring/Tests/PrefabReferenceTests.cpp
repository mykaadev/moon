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
