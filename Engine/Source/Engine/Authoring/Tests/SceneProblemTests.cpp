#include "MAuthoringTestProject.h"
#include "SceneEditing/Library/FSceneProblems.h"
#include "SceneProblemTestTypes.h"

TEST_CASE("Missing assets and entities are found in properties, structs, lists and lists of structs")
{
    MAuthoringTestProject Project;
    Project.Types.Register<FProblemTestComponent>();
    const MEntity Map = MAuthoringTestProject::AddSprite(*Project.World, "Map", MAuthoringTestProject::Gray);
    const FAssetId Gone = FAssetId::New();
    const FEntityRef Nowhere = FEntityRef(FEntityId::New());
    FProblemTestComponent& Test = Map.AddComponent<FProblemTestComponent>();
    Test.Numbers.SetNum(2);
    Test.Picture = Gone;
    Test.Home.Target = Nowhere;
    Test.Pictures = {Project.RockId, Gone};
    Test.Places.SetNum(2);
    Test.Places[0].Target = FEntityRef(Map.GetId());
    Test.Places[1].Picture = Gone;
    Test.Places[1].Target = Nowhere;

    const TArray<FSceneProblem> Problems = FSceneProblems::Find(*Project.World, Project.Types, *Project.Registry);
    const TArray<FString> Paths = {"Picture", "Home.Target", "Pictures[1]", "Places[1].Picture", "Places[1].Target"};
    REQUIRE(Problems.Num() == Paths.Num());
    for (int32 Index = 0; Index < Paths.Num(); ++Index)
    {
        CHECK(Problems[Index].Path == FString::Format("Problem Test.{}", Paths[Index]));
        CHECK(Problems[Index].FixLabel == "Clear");
        CHECK(Problems[Index].FixLine.EndsWith(FString::Format("--path=Problem Test.{}", Paths[Index])));
    }
    CHECK(Problems[0].Message == FString::Format("points at the asset {}, which no longer exists.", Gone.ToString()));
    CHECK(Problems[1].Message == FString::Format("points at the entity {}, which is not in the scene.", Nowhere.Id.ToString()));
}

TEST_CASE("The fix of a problem goes to its own entity, also when others have the same name")
{
    MAuthoringTestProject Project;
    const FAssetId Gone = FAssetId::New();
    TArray<MEntity> Entities;
    for (const FStringView Name : {"Rock", "Rock", "Lamp, red", "Tree"})
    {
        const MEntity Entity = MAuthoringTestProject::AddSprite(*Project.World, Name, MAuthoringTestProject::Gray);
        Entity.EditComponent<FSpriteComponent>().Texture = Gone;
        Entity.RemoveComponent<FTransformComponent>();
        Entities.Add(Entity);
    }

    const TArray<FSceneProblem> Problems = FSceneProblems::Find(*Project.World, Project.Types, *Project.Registry);
    REQUIRE(Problems.Num() == 2 * Entities.Num());
    for (const FSceneProblem& Problem : Problems)
    {
        const FString Reference = FWorldCommands::GetReference(Problem.Entity);
        CHECK(Problem.FixLine == (Problem.FixLabel == "Clear"
                ? FString::Format("property.reset --entity={} --path=Sprite.Texture", Reference)
                : FString::Format("component.add --entity={} --component=Transform", Reference)));
        REQUIRE(Project.Run(Problem.FixLine).IsOk());
    }
    for (const MEntity Entity : Entities)
    {
        CHECK(!Entity.GetComponent<FSpriteComponent>().Texture.IsValid());
        CHECK(Entity.HasComponent<FTransformComponent>());
    }
    CHECK(FSceneProblems::Find(*Project.World, Project.Types, *Project.Registry).IsEmpty());
}
