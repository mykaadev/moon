#include "AnyOfEditTestTypes.h"
#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"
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

TEST_CASE("Commands set a value of any type and the values inside it, and undo takes them back")
{
    MEffectsTest Test;
    REQUIRE(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnUse --value={ Type = \"Heal\", Amount = 25 }").IsOk());
    REQUIRE(Test.Get().OnUse.Find<FEditTestHeal>() != nullptr);
    CHECK(Test.Get().OnUse.Find<FEditTestHeal>()->Amount == 25);
    REQUIRE(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnUse.Amount --value=7").IsOk());
    CHECK(Test.Get().OnUse.Find<FEditTestHeal>()->Amount == 7);
    REQUIRE(Test.Project.Run("property.reset --entity=Bread --path=EditTestEffects.OnUse.Amount").IsOk());
    CHECK(Test.Get().OnUse.Find<FEditTestHeal>()->Amount == 10);
    REQUIRE(Test.Project.Transactions.Undo().IsOk());
    CHECK(Test.Get().OnUse.Find<FEditTestHeal>()->Amount == 7);

    REQUIRE(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnEat --value=[{ Type = \"Show\" }, { Type = \"Heal\" }]").IsOk());
    REQUIRE(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnEat[1].Amount --value=3").IsOk());
    CHECK(Test.Get().OnEat[1].Find<FEditTestHeal>()->Amount == 3);
    CHECK(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnEat[0].Amount --value=3").IsError());

    REQUIRE(Test.Project.Document->Save().IsOk());
    Test.Project.Reopen();
    CHECK(Test.Get().OnUse.Find<FEditTestHeal>()->Amount == 7);
    CHECK(Test.Get().OnEat[1].Find<FEditTestHeal>()->Amount == 3);
}

TEST_CASE("A command cannot set a value of a type that nothing knows")
{
    MEffectsTest Test;
    REQUIRE(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnUse --value={ Type = \"Heal\" }").IsOk());
    const TResult<FCommandResult> Set = Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnUse --value={ Type = \"Hurt\" }");
    REQUIRE(Set.IsError());
    CHECK(Set.GetError().Message == "EditTestEffects.OnUse names the type 'Hurt', which Effect does not have.");
    CHECK(Test.Get().OnUse.Find<FEditTestHeal>() != nullptr);
    CHECK(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnEat[0].Amount --value=3").IsError());
}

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

TEST_CASE("The assets and entities inside a value of any type are found, and missing ones are problems")
{
    MEffectsTest Test;
    const FString Picture = FAssetId::New().ToString();
    const FString Place = FEntityId::New().ToString();
    REQUIRE(Test.Project.Run(FString::Format("property.set --entity=Bread --path=EditTestEffects.OnEat --value=[{{ Type = \"Show\", Picture = \"{}\", Where = \"{}\" }}]", Picture, Place)).IsOk());
    const TArray<FSceneProblem> Problems = Test.FindProblems();
    REQUIRE(Problems.Num() == 2);
    CHECK(Problems[0].Path == "Edit Test Effects.OnEat[0].Picture");
    CHECK(Problems[1].Path == "Edit Test Effects.OnEat[0].Where");

    const FString Text = LSceneLibrary::WriteObject(Test.Project.World->FindById(Test.Id), Test.Project.Types, Test.Project.Library);
    const TResult<TArray<FFoundId>> Assets = LIdSearchLibrary::FindInObject(Text, EPropertyType::AssetId, &Test.Project.Types);
    REQUIRE(Assets.IsOk());
    REQUIRE(Assets->Num() == 1);
    CHECK((*Assets)[0].Id.ToString() == Picture);
    const TResult<TArray<FFoundId>> Entities = LIdSearchLibrary::FindInObject(Text, EPropertyType::EntityRef, &Test.Project.Types);
    REQUIRE(Entities.IsOk());
    REQUIRE(Entities->Num() == 1);
    CHECK((*Entities)[0].Id.ToString() == Place);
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

TEST_CASE("A command takes the id of an asset with either quotation marks and without")
{
    for (const FStringView Mark : {"'", "\"", ""})
    {
        MEffectsTest Test;
        const FString Picture = Test.Project.RockId.ToString();
        REQUIRE(Test.Project.Run("property.set --entity=Bread --path=EditTestEffects.OnEat --value=[{ Type = \"Show\" }]").IsOk());
        const TResult<FCommandResult> Set = Test.Project.Run(FString::Format("property.set --entity=Bread --path=EditTestEffects.OnEat[0].Picture --value={}{}{}", Mark, Picture, Mark));
        const FString Error = Set.IsError() ? Set.GetError().Message : FString();
        CHECK_MESSAGE(Set.IsOk(), doctest::String(Error.GetCStr()));
        CHECK(Test.Project.Run("property.get --entity=Bread --path=EditTestEffects.OnEat[0].Picture")->Message.Contains(Picture));
    }
}
