#include "AnyOfEditTestTypes.h"
#include "Authoring/SceneEditing/Libraries/LSceneProblemsLibrary.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "MAuthoringTestProject.h"

// A project whose scene Arena holds an entity named Bread with effects
class MEffectsTest final
{
public: // Functions
    explicit MEffectsTest()
    {
        Kinds.Register<FEditTestEffect, FEditTestHeal>("Heal");
        Kinds.Register<FEditTestEffect, FEditTestShow>("Show");
        Project.Types.Register<CEditTestEffectsComponent>();
        const FEntity Bread = MAuthoringTestProject::AddSprite(*Project.World, "Bread", MAuthoringTestProject::Gray);
        (void)Bread.AddComponent<CEditTestEffectsComponent>();
        Id = Bread.GetId();
        REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    }

    /** The effects of the entity */
    [[nodiscard]] const CEditTestEffectsComponent& Get() const
    {
        return Project.World->FindById(Id).GetComponent<CEditTestEffectsComponent>();
    }

    /** What is wrong in the scene */
    [[nodiscard]] TArray<FSceneProblem> FindProblems()
    {
        return LSceneProblemsLibrary::Find(*Project.World, Project.Types, *Project.Registry);
    }

    MKindRegistry Kinds;
    MAuthoringTestProject Project;
    FEntityId Id;
};

TEST_CASE("A scene keeps the text of a type that is gone, shows it as a problem, and clears it when asked")
{
    MEffectsTest Test;
    const FString Line = "OnUse = { Type = \"Burn\", Heat = 9000 }";
    const FString Text = Test.Project.ReadObject(Test.Id);
    REQUIRE(Text.Contains("[Components.EditTestEffects]\n"));
    Test.Project.WriteObject(Test.Id, Text.Replace("[Components.EditTestEffects]\n", FString::Format("[Components.EditTestEffects]\n{}\n", Line)));
    Test.Project.Reopen();
    CHECK_FALSE(Test.Get().OnUse.IsSet());
    const TArray<FSceneProblem> Problems = Test.FindProblems();
    REQUIRE(Problems.Num() == 1);
    CHECK(Problems[0].Path == "Edit Test Effects.OnUse");
    CHECK(Problems[0].Message == "names the type 'Burn', which Effect does not have.");

    // Another change saves the object, and the text stays
    REQUIRE(Test.Project.Run("property.set --entity=Bread --path=Sprite.Size --value=[4, 4]").IsOk());
    REQUIRE(Test.Project.Document->Save().IsOk());
    CHECK(Test.Project.ReadObject(Test.Id).Contains(Line));
    REQUIRE(Test.Project.Run(Problems[0].FixLine).IsOk());
    CHECK(Test.FindProblems().IsEmpty());
    REQUIRE(Test.Project.Document->Save().IsOk());
    CHECK_FALSE(Test.Project.ReadObject(Test.Id).Contains("Burn"));
}

TEST_CASE("An instance changes a value of any type as a whole, and an apply gives it to the prefab and its other instances")
{
    MEffectsTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Loaf = MAuthoringTestProject::AddSprite(*Source, "Loaf", MAuthoringTestProject::Gray);
    Loaf.AddComponent<CEditTestEffectsComponent>().OnUse = FEditTestHeal();
    (void)Project.WritePrefab("Loaf", *Source);
    Project.ReadContentAgain();
    const FEntityId Changed = Project.Place("Loaf").GetId();
    const FEntityId Follower = Project.Place("Loaf").GetId();
    const auto GetAmount = [&Project](FEntityId Id)
    {
        const FEditTestHeal* const Heal = Project.World->FindById(Id).GetComponent<CEditTestEffectsComponent>().OnUse.Find<FEditTestHeal>();
        return Heal != nullptr ? Heal->Amount : 0;
    };
    CHECK(GetAmount(Changed) == 10);
    const FString Entity = FString::Format("--entity=#{}", Project.World->FindById(Changed).GetNumber());
    REQUIRE(Project.Run(FString::Format("property.set {} --path=EditTestEffects.OnUse.Amount --value=40", Entity)).IsOk());
    REQUIRE(Project.Document->Save().IsOk());
    CHECK(Project.ReadObject(Changed).Contains("OnUse = { Type = \"Heal\", Amount = 40 }"));
    CHECK_FALSE(Project.ReadObject(Follower).Contains("OnUse"));
    Project.Reopen();
    CHECK(GetAmount(Changed) == 40);
    CHECK(GetAmount(Follower) == 10);

    REQUIRE(Project.Run(FString::Format("prefab.apply --entity=#{}", Project.World->FindById(Changed).GetNumber())).IsOk());
    CHECK(GetAmount(Follower) == 40);
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(GetAmount(Follower) == 10);
    CHECK(GetAmount(Changed) == 40);
}
