#include "MAuthoringTestProject.h"
#include "SceneSaveTestTypes.h"

// The scene Arena with three entities, saved, that counts how often one is written as text
class MSaveTest final
{
public: // Functions
    /** Constructor */
    MSaveTest()
    {
        Project.Types.Register<FSaveTestComponent>();
        Lamp = Add("Lamp");
        Door = Add("Door");
        Wall = Add("Wall");
        REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
        REQUIRE(Project.Document->GetUnsavedCount() == 0);
        GetWrites() = 0;
    }

    /** Adds an entity named Name that counts its texts; its id */
    FEntityId Add(FStringView Name)
    {
        const MEntity Entity = MAuthoringTestProject::AddSprite(*Project.World, Name, MAuthoringTestProject::Gray);
        Entity.AddComponent<FSaveTestComponent>().Number.Value = 7;
        return Entity.GetId();
    }

    /** Changes the entity Name, and counts the unsaved objects as the title of the editor does */
    void Change(FStringView Name)
    {
        REQUIRE(Project.Run(FString::Format("property.set --entity={} --path=Sprite.Size --value=[9, 9]", Name)).IsOk());
        REQUIRE(Project.Document->GetUnsavedCount() == 1);
        GetWrites() = 0;
    }

    /** Changes the file of the entity Id as another program would */
    void ChangeOnDisk(FEntityId Id) const
    {
        Project.WriteObject(Id, Project.ReadObject(Id).Replace("#808080FF", "#00FF00FF"));
    }

    /** How often an entity was written as text */
    [[nodiscard]] static int32& GetWrites() { return TPropertyType<FSaveTestNumber>::Writes; }

public: // Variables
    /** The project */
    MAuthoringTestProject Project;

    /** The ids of the entities */
    FEntityId Lamp;
    FEntityId Door;
    FEntityId Wall;
};

TEST_CASE("Saving a counted scene writes each entity as text once")
{
    MSaveTest Test;
    Test.Change("Lamp");
    const TResult<int32> Saved = Test.Project.Document->Save();
    REQUIRE(Saved.IsOk());
    CHECK(*Saved == 1);
    CHECK(MSaveTest::GetWrites() == 3);
    CHECK(Test.Project.ReadObject(Test.Lamp).Contains("[9.0, 9.0]"));
    CHECK(Test.Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("Looking for conflicts writes only the entities whose files another program changed")
{
    MSaveTest Test;
    Test.Change("Lamp");
    CHECK(Test.Project.Document->GetConflicts().IsEmpty());
    CHECK(MSaveTest::GetWrites() == 0);

    Test.ChangeOnDisk(Test.Door);
    REQUIRE(FFileSystem::DeleteFile(FScene::GetEntityFile(Test.Project.Document->GetEntitiesDirectory(), Test.Wall)).IsOk());
    CHECK(Test.Project.Document->GetConflicts() == TArray<FString>{"Door", "Wall (deleted)"});
    CHECK(MSaveTest::GetWrites() == 1);
}

TEST_CASE("An object that was never saved counts as unsaved without its text, and a deleted one counts too")
{
    MSaveTest Test;
    REQUIRE(Test.Project.Run("entity.duplicate Lamp").IsOk());
    REQUIRE(Test.Project.Run("entity.delete Door").IsOk());
    MSaveTest::GetWrites() = 0;
    CHECK(Test.Project.Document->GetUnsavedCount() == 2);
    CHECK(MSaveTest::GetWrites() == 2);
    CHECK(Test.Project.Document->GetUnsavedNames().Num() == 2);

    // A file that is gone is no conflict when the object was deleted here too
    REQUIRE(FFileSystem::DeleteFile(FScene::GetEntityFile(Test.Project.Document->GetEntitiesDirectory(), Test.Door)).IsOk());
    CHECK(Test.Project.Document->GetConflicts().IsEmpty());
    const TResult<int32> Saved = Test.Project.Document->Save();
    REQUIRE(Saved.IsOk());
    CHECK(*Saved == 2);
    CHECK(Test.Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("An object whose file another program named in capital letters can be saved again and again")
{
    MSaveTest Test;
    const FString& Folder = Test.Project.Document->GetEntitiesDirectory();
    const FString Capitals = FString::Format("{}.{}", Test.Lamp.ToString().ToUpper(), FScene::EntityExtension);
    REQUIRE(FFileSystem::Move(FScene::GetEntityFile(Folder, Test.Lamp), FPath::Combine(Folder, Capitals)).IsOk());
    Test.Project.Reopen();

    // The first save writes the file under the object's own name
    Test.Change("Lamp");
    REQUIRE(Test.Project.Document->Save().IsOk());
    Test.Change("Door");
    CHECK(Test.Project.Document->GetConflicts().IsEmpty());
    CHECK(Test.Project.Document->Save().IsOk());
}
