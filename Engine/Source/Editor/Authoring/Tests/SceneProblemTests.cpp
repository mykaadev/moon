#include "Authoring/SceneEditing/Libraries/LSceneProblemsLibrary.h"
#include "MAuthoringTestProject.h"
#include "SceneProblemTestTypes.h"

TEST_CASE("Missing assets and entities are found in properties, structs, lists and lists of structs")
{
    MAuthoringTestProject Project;
    Project.Types.Register<CProblemTestComponent>();
    const FEntity Map = MAuthoringTestProject::AddSprite(*Project.World, "Map", MAuthoringTestProject::Gray);
    const FAssetId Gone = FAssetId::New();
    const FEntityRef Nowhere = FEntityRef(FEntityId::New());
    CProblemTestComponent& Test = Map.AddComponent<CProblemTestComponent>();
    Test.Numbers.SetNum(2);
    Test.Picture = Gone;
    Test.Home.Target = Nowhere;
    Test.Pictures = {Project.RockId, Gone};
    Test.Places.SetNum(2);
    Test.Places[0].Target = FEntityRef(Map.GetId());
    Test.Places[1].Picture = Gone;
    Test.Places[1].Target = Nowhere;

    const TArray<FSceneProblem> Problems = LSceneProblemsLibrary::Find(*Project.World, Project.Types, *Project.Registry);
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
