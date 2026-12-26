
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAuthoringTestProject.h"

TEST_CASE("The list of entities gives what each one is, and its id finds it again")
{
    MAuthoringTestProject Project;
    const FEntity Ship = MAuthoringTestProject::AddSprite(*Project.World, "Ship", MAuthoringTestProject::Gray);
    const FEntity Sail = MAuthoringTestProject::AddSprite(*Project.World, "Sail", MAuthoringTestProject::Gray);
    REQUIRE(Sail.SetParent(Ship));
    const TResult<FCommandResult> List = Project.Run("entity.list --search=Sail");
    REQUIRE(List.IsOk());
    REQUIRE(List->Table->Rows.Num() == 1);
    const TArray<FString>& Row = List->Table->Rows[0];
    CHECK(Row[0] == "Sail");
    CHECK(Row[1] == FString::Format("#{}", Sail.GetNumber()));
    CHECK(Row[2].Contains("Sprite"));
    CHECK(Row[3] == "Ship");
    CHECK(Row.Last() == Sail.GetId().ToString());

    // The id stays right after another entity took the name
    Sail.SetName("Mast");
    const TResult<FCommandResult> Shown = Project.Run(FString::Format("entity.show --entity={}", Row.Last()));
    REQUIRE(Shown.IsOk());
    CHECK(Shown->Message.Contains("Mast"));
    const TResult<FCommandResult> Gone = Project.Run(FString::Format("entity.show --entity={}", FEntityId::New().ToString()));
    REQUIRE(Gone.IsError());
    CHECK(Gone.GetError().Message.Contains("No entity has the id"));
}

TEST_CASE("Property.get reads one value, a struct or a whole component")
{
    MAuthoringTestProject Project;
    const FEntity Ship = MAuthoringTestProject::AddSprite(*Project.World, "Ship", MAuthoringTestProject::Gray);
    Ship.EditComponent<CTransformComponent>().Local.Location = FVector(1.0f, 2.0f, 3.0f);
    const TResult<FCommandResult> Location = Project.Run("property.get Transform.Local.Location --entity=Ship");
    REQUIRE(Location.IsOk());
    CHECK(Location->Message == "[1.0, 2.0, 3.0]");
    const TResult<FCommandResult> Local = Project.Run("property.get Transform.Local --entity=Ship");
    REQUIRE(Local.IsOk());
    REQUIRE(Local->Table.IsSet());
    CHECK(Local->Table->Rows.Contains(TArray<FString>({"Location", "[1.0, 2.0, 3.0]"})));
    const TResult<FCommandResult> Sprite = Project.Run("property.get Sprite --entity=Ship");
    REQUIRE(Sprite.IsOk());
    CHECK(Sprite->Table->Rows.ContainsByPredicate([](const TArray<FString>& Row)
    {
        return Row[0] == "Tint";
    }));
    CHECK(Project.Run("property.get Light --entity=Ship").IsError());
    CHECK(Project.Run("property.get Transform.Nothing --entity=Ship").IsError());
}

TEST_CASE("The reading commands read the world that shows, while changes go to the edited one")
{
    MAuthoringTestProject Project;
    const TUniquePtr<MWorld> Game = MWorld::Create();
    (void)MAuthoringTestProject::AddSprite(*Game, "Ghost", MAuthoringTestProject::Gray);
    CHECK(Project.Run("entity.show --entity=Ghost").IsError());
    Project.Shown = Game.Get();
    CHECK(Project.Run("entity.show --entity=Ghost").IsOk());
    CHECK(Project.Run("property.get Transform.Local.Location --entity=Ghost").IsOk());
    CHECK(Project.Run("entity.list --search=Ghost")->Table->Total == 1);
    CHECK(Project.Run("property.set Transform.Local.Location [1.0, 0.0, 0.0] --entity=Ghost").IsError());
}

TEST_CASE("The lists of assets and of problems")
{
    MAuthoringTestProject Project;
    const TResult<FCommandResult> Prefabs = Project.Run("asset.list --type=Prefab --search=Rock");
    REQUIRE(Prefabs.IsOk());
    REQUIRE(Prefabs->Table->Rows.Num() == 1);
    CHECK(Prefabs->Table->Rows[0][0] == "Rock");
    CHECK(Prefabs->Table->Rows[0][1] == "Prefab");
    CHECK(Prefabs->Table->Rows[0][3] == Project.RockId.ToString());
    CHECK(Project.Run("asset.list --type=Prefab")->Table->Total <= Project.Run("asset.list")->Table->Total);
    CHECK(Project.Run("asset.list --type=Nothing").IsError());

    CHECK(Project.Run("scene.problems")->Table->Total == 0);
    const FEntity Ship = MAuthoringTestProject::AddSprite(*Project.World, "Ship", MAuthoringTestProject::Gray);
    Ship.EditComponent<CSpriteComponent>().Texture = FAssetId::New();
    const TResult<FCommandResult> Problems = Project.Run("scene.problems");
    REQUIRE(Problems.IsOk());
    REQUIRE(Problems->Table->Rows.Num() == 1);
    CHECK(Problems->Table->Rows[0][0].Contains("Ship"));
    CHECK(Problems->Table->Rows[0][1].Contains("Sprite"));
}

TEST_CASE("A command that only reads is never one that undo takes back, and a list is something read")
{
    const MAuthoringTestProject Project;
    int32 Lists = 0;
    for (const FCommandDesc& Command : Project.Commands.GetCommands())
    {
        CAPTURE(Command.Id);
        CHECK_FALSE((Command.bReadsOnly && Command.bUndoable));
        CHECK_FALSE((Command.bAnswersList && !Command.bReadsOnly));
        Lists += Command.bAnswersList ? 1 : 0;
    }
    CHECK(Lists >= 3);
}
