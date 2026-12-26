#include "Core/Math/Types/FRandomStream.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"
#include "SceneSaveTestTypes.h"

// The scene Arena with three entities, saved, that counts how often one is written as text
class MSaveTest final
{
public: // Functions
    /** Constructor */
    MSaveTest()
    {
        Project.Types.Register<CSaveTestComponent>();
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
        const FEntity Entity = MAuthoringTestProject::AddSprite(*Project.World, Name, MAuthoringTestProject::Gray);
        Entity.AddComponent<CSaveTestComponent>().Number.Value = 7;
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

TEST_CASE("Saving a counted scene writes only the changed entity as text, and once")
{
    MSaveTest Test;
    Test.Change("Lamp");
    const TResult<int32> Saved = Test.Project.Document->Save();
    REQUIRE(Saved.IsOk());
    CHECK(*Saved == 1);
    CHECK(MSaveTest::GetWrites() == 1);
    CHECK(Test.Project.ReadObject(Test.Lamp).Contains("[9.0, 9.0]"));
    CHECK(Test.Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("A scene that is counted is written whole under a new name, and again when its files are gone")
{
    MSaveTest Test;
    MSceneDocument& Document = *Test.Project.Document;
    const auto GetFileCount = [&Document]()
    {
        return LSceneLibrary::FindEntityFiles(Document.GetEntitiesDirectory())->Num();
    };

    // The three entities and the settings of the scene
    const FString First = Document.GetSceneFile();
    Test.Change("Lamp");
    REQUIRE(Document.SaveAs("Second").IsOk());
    CHECK(GetFileCount() == 4);
    CHECK(Document.GetUnsavedCount() == 0);
    CHECK_FALSE(Test.Project.ReadObject(First, Test.Lamp).Contains("[9.0, 9.0]"));
    CHECK(Test.Project.ReadObject(Test.Lamp).Contains("[9.0, 9.0]"));

    // The folder of the entities is made again too
    Test.Change("Door");
    REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(Document.GetEntitiesDirectory()).IsOk());
    REQUIRE(LFileSystemLibrary::DeleteFile(Document.GetSceneFile()).IsOk());
    REQUIRE(Document.Save(true).IsOk());
    CHECK(GetFileCount() == 4);
    CHECK(Document.GetUnsavedCount() == 0);
}

TEST_CASE("A save that cannot write one file leaves what it did not write unsaved")
{
    MSaveTest Test;
    MSceneDocument& Document = *Test.Project.Document;
    const FEntityId Ids[] = {Test.Lamp, Test.Door, Test.Wall};
    for (const FStringView Name : {"Lamp", "Door", "Wall"})
    {
        REQUIRE(Test.Project.Run(FString::Format("property.set --entity={} --path=Sprite.Size --value=[9, 9]", Name)).IsOk());
    }
    REQUIRE(Document.GetUnsavedCount() == 3);

    // A folder with a file in it cannot be replaced
    const FString DoorFile = LSceneLibrary::GetEntityFile(Document.GetEntitiesDirectory(), Test.Door);
    REQUIRE(LFileSystemLibrary::DeleteFile(DoorFile).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(DoorFile, "Note.txt"), "note").IsOk());
    REQUIRE(Document.Save(true).IsError());
    CHECK(Document.IsUnsaved(Test.Project.World->FindById(Test.Door)));
    CHECK(Document.GetUnsavedCount() == Document.GetUnsavedNames().Num());
    for (const FEntityId Id : Ids)
    {
        const bool bWritten = Id != Test.Door && Test.Project.ReadObject(Id).Contains("[9.0, 9.0]");
        CHECK(Document.IsUnsaved(Test.Project.World->FindById(Id)) != bWritten);
    }

    REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(DoorFile).IsOk());
    REQUIRE(Document.Save(true).IsOk());
    CHECK(Document.GetUnsavedCount() == 0);
    for (const FEntityId Id : Ids)
    {
        CHECK(Test.Project.ReadObject(Id).Contains("[9.0, 9.0]"));
    }
}

TEST_CASE("A scene whose file lost its id is not saved, and its changes stay unsaved")
{
    MSaveTest Test;
    MSceneDocument& Document = *Test.Project.Document;
    Test.Change("Lamp");
    REQUIRE(LFileSystemLibrary::WriteTextFile(Document.GetSceneFile(), "no head").IsOk());
    Document.ReadAssetId();
    CHECK(Document.Save(true).IsError());
    CHECK(Document.GetUnsavedCount() == 1);
}

TEST_CASE("Each entity knows whether it is saved, and all of an instance goes with its root")
{
    MSaveTest Test;
    const FEntity Rock = Test.Project.Place("Rock");
    REQUIRE(Rock.GetChildren().Num() > 0);
    const FEntity Part = Rock.GetChildren()[0];
    const FEntity Loose = Test.Project.World->CreateEntity("Loose");
    MSceneDocument& Document = *Test.Project.Document;
    const auto IsUnsaved = [&Test, &Document](FEntityId Id)
    {
        return Document.IsUnsaved(Test.Project.World->FindById(Id));
    };
    CHECK(Document.IsUnsaved(Rock));
    CHECK(Document.IsUnsaved(Part));
    CHECK_FALSE(IsUnsaved(Test.Lamp));
    CHECK_FALSE(Document.IsUnsaved(Loose));

    REQUIRE(Document.Save().IsOk());
    CHECK_FALSE(Document.IsUnsaved(Rock));
    CHECK_FALSE(Document.IsUnsaved(Part));

    // Asked after each change, the answer is never the one from before
    Test.Change("Lamp");
    CHECK(IsUnsaved(Test.Lamp));
    CHECK_FALSE(IsUnsaved(Test.Door));
    CHECK(MSaveTest::GetWrites() == 0);
    REQUIRE(Test.Project.Transactions.Undo().IsOk());
    CHECK_FALSE(IsUnsaved(Test.Lamp));
    REQUIRE(Test.Project.Transactions.Redo().IsOk());
    CHECK(IsUnsaved(Test.Lamp));
}

TEST_CASE("Looking for conflicts writes only the entities whose files another program changed")
{
    MSaveTest Test;
    Test.Change("Lamp");
    CHECK(Test.Project.Document->GetConflicts().IsEmpty());
    CHECK(MSaveTest::GetWrites() == 0);

    Test.ChangeOnDisk(Test.Door);
    REQUIRE(LFileSystemLibrary::DeleteFile(LSceneLibrary::GetEntityFile(Test.Project.Document->GetEntitiesDirectory(), Test.Wall)).IsOk());
    CHECK(Test.Project.Document->GetConflicts() == TArray<FString>{"Door", "Wall (deleted)"});
    CHECK(MSaveTest::GetWrites() == 1);
}

TEST_CASE("Save All looks for conflicts once, also with several documents open")
{
    MSaveTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    Other.New();
    Project.Other = &Other;

    // Another program made the same change, which each look compares with the text of the entity
    Test.Change("Lamp");
    Project.WriteObject(Test.Lamp, LSceneLibrary::WriteObject(Project.World->FindById(Test.Lamp), Project.Types, Project.Library));
    MSaveTest::GetWrites() = 0;
    REQUIRE(Project.Run("file.saveAll").IsOk());
    CHECK(MSaveTest::GetWrites() == 1 + 1);
    CHECK(Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("Save All writes nothing when one of several documents has a conflict")
{
    MSaveTest Test;
    MAuthoringTestProject& Project = Test.Project;
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    const FString RockFile = Project.GetPrefabFile("Rock");
    REQUIRE(Other.Open(RockFile).IsOk());
    Project.Other = &Other;
    Test.Change("Lamp");
    const FEntity Rock = OtherWorld->FindEntity("Rock");
    Rock.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    const FString Changed = Project.ReadObject(RockFile, Rock.GetId()).Replace("#808080FF", "#00FF00FF");
    Project.WriteObject(RockFile, Rock.GetId(), Changed);
    const TResult<FCommandResult> Saved = Project.Run("file.saveAll");
    REQUIRE(Saved.IsError());
    CHECK(Saved.GetError().Message.Contains("Rock is not saved"));
    CHECK_FALSE(Project.ReadObject(Test.Lamp).Contains("[9.0, 9.0]"));
    CHECK(Project.ReadObject(RockFile, Rock.GetId()) == Changed);
}

TEST_CASE("A scene that changes only as it follows a prefab saved with it is not written over the changes of another program")
{
    // The rock of the scene is red. When the prefab becomes red too, that is no difference any more
    MAuthoringTestProject Project;
    const FEntityId Lamp = MAuthoringTestProject::AddSprite(*Project.World, "Lamp", MAuthoringTestProject::Gray).GetId();
    const FEntity Placed = Project.Place("Rock");
    const FEntityId Id = Placed.GetId();
    Placed.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    const FString Arena = Project.Document->GetSceneFile();
    const TUniquePtr<MWorld> OtherWorld = MWorld::Create();
    MTransactions OtherHistory(*OtherWorld, Project.Types);
    MSceneDocument Other(OtherHistory, Project.Types, Project.Content, Project.Library);
    REQUIRE(Other.Open(Arena).IsOk());
    REQUIRE(Other.GetUnsavedCount() == 0);
    REQUIRE(Project.Run("prefab.edit Rock").IsOk());
    Project.Other = &Other;
    Project.World->FindEntity("Rock").EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    const FString Before = Project.ReadObject(Arena, Id);
    Project.WriteObject(Arena, Lamp, Project.ReadObject(Arena, Lamp).Replace("#808080FF", "#00FF00FF"));
    const TResult<FCommandResult> Saved = Project.Run("file.saveAll");
    REQUIRE(Saved.IsError());
    CHECK(Saved.GetError().Message.Contains("Lamp"));
    CHECK(Project.ReadObject(Arena, Id) == Before);
}

TEST_CASE("An object that was never saved counts as unsaved without its text, and a deleted one counts too")
{
    MSaveTest Test;
    REQUIRE(Test.Project.Run("entity.duplicate Lamp").IsOk());
    REQUIRE(Test.Project.Run("entity.delete Door").IsOk());
    MSaveTest::GetWrites() = 0;
    CHECK(Test.Project.Document->GetUnsavedCount() == 2);
    CHECK(MSaveTest::GetWrites() == 0);
    CHECK(Test.Project.Document->GetUnsavedNames().Num() == 2);

    // A file that is gone is no conflict when the object was deleted here too
    REQUIRE(LFileSystemLibrary::DeleteFile(LSceneLibrary::GetEntityFile(Test.Project.Document->GetEntitiesDirectory(), Test.Door)).IsOk());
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
    const FString Capitals = FString::Format("{}.{}", Test.Lamp.ToString().ToUpper(), LSceneLibrary::EntityExtension);
    REQUIRE(LFileSystemLibrary::Move(LSceneLibrary::GetEntityFile(Folder, Test.Lamp), LPathLibrary::Combine(Folder, Capitals)).IsOk());
    Test.Project.Reopen();

    // The first save writes the file under the object's own name
    Test.Change("Lamp");
    REQUIRE(Test.Project.Document->Save().IsOk());
    Test.Change("Door");
    CHECK(Test.Project.Document->GetConflicts().IsEmpty());
    CHECK(Test.Project.Document->Save().IsOk());
}

TEST_CASE("After an edit only the changed object is compared with its file, and after a save none is")
{
    MSaveTest Test;
    REQUIRE(Test.Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    MSaveTest::GetWrites() = 0;
    CHECK(Test.Project.Document->GetUnsavedCount() == 1);
    CHECK(MSaveTest::GetWrites() == 1);

    // Undone, it is as its file again
    REQUIRE(Test.Project.Transactions.Undo().IsOk());
    MSaveTest::GetWrites() = 0;
    CHECK(Test.Project.Document->GetUnsavedCount() == 0);
    CHECK(MSaveTest::GetWrites() == 1);

    Test.Change("Door");
    REQUIRE(Test.Project.Document->Save().IsOk());
    MSaveTest::GetWrites() = 0;
    CHECK(Test.Project.Document->GetUnsavedCount() == 0);
    CHECK(MSaveTest::GetWrites() == 0);
}

TEST_CASE("However a scene is edited, undone and saved, the unsaved count is that of a full comparison")
{
    // The names compare every object with its file each time
    MSaveTest Test;
    MAuthoringTestProject& Project = Test.Project;
    FRandomStream Random(1234);
    int32 Done[14] = {};
    for (int32 Step = 0; Step < 600; ++Step)
    {
        TArray<FEntity> Entities;
        Project.World->Each<CNameComponent>(
            [&Entities, &Project](FEntity Entity, const CNameComponent&)
        {
            if (Entity != Project.Document->GetSettings())
            {
                Entities.Add(Entity);
            }
        });
        const auto Pick = [&Entities, &Random]()
        {
            return Entities.IsEmpty() ? FString("Lamp") : LWorldCommandsLibrary::GetReference(Entities[Random.IntInRange(0, Entities.Num() - 1)]);
        };
        const int32 Kind = Entities.Num() > 40 ? 1 : Random.IntInRange(0, 13);
        bool bDone = false;
        switch (Kind)
        {
        case 0:
            bDone = Project.Run(FString::Format("entity.duplicate {}", Pick())).IsOk();
            break;
        case 1:
            bDone = Project.Run(FString::Format("entity.delete {}", Pick())).IsOk();
            break;
        case 2:
            bDone = Project.Run(FString::Format("property.set --entity={} --path=Sprite.Size --value=[{}, 9]", Pick(), Random.IntInRange(1, 3))).IsOk();
            break;
        case 3:
            bDone = Project.Run(FString::Format("entity.move --entities={} --folder=Folder{}", Pick(), Random.IntInRange(1, 2))).IsOk();
            break;
        case 4:
            bDone = Project.Run("prefab.place Rock").IsOk();
            break;
        case 5:
            bDone = Project.Run(FString::Format("prefab.unpack {}", Pick())).IsOk();
            break;
        case 6:
            bDone = Project.Run(FString::Format("entity.group --entities={},{}", Pick(), Pick())).IsOk();
            break;
        case 7:
            bDone = Project.Run(FString::Format("entity.ungroup {}", Pick())).IsOk();
            break;
        case 8:
            bDone = Project.Run(FString::Format("entity.setActive --entity={} --active={}", Pick(), Random.Chance(0.5f))).IsOk();
            break;
        case 9:
            bDone = Project.Run(FString::Format("prefab.apply {}", Pick())).IsOk();
            break;
        case 10:
            bDone = Project.Run(FString::Format("prefab.revert {}", Pick())).IsOk();
            break;
        case 11:
            bDone = Project.Transactions.Undo().IsOk();
            break;
        case 12:
            bDone = Project.Transactions.Redo().IsOk();
            break;
        default:
            bDone = Random.Chance(0.2f) && Project.Document->Save(true).IsOk();
            break;
        }
        Done[Kind] += bDone ? 1 : 0;

        // Not after each step, so that several changes are counted together too
        if (Random.Chance(0.6f))
        {
            CAPTURE(Step);
            CAPTURE(Kind);
            REQUIRE(Project.Document->GetUnsavedCount() == Project.Document->GetUnsavedNames().Num());
            int32 Living = 0;
            for (const FString& Name : Project.Document->GetUnsavedNames())
            {
                Living += Name.EndsWith(" (deleted)") ? 0 : 1;
            }
            int32 Marked = 0;
            for (const FEntity Object : LSceneLibrary::GetObjectEntities(*Project.World))
            {
                Marked += Project.Document->IsUnsaved(Object) ? 1 : 0;
            }
            REQUIRE(Marked == Living);
        }
    }
    for (const int32 Count : Done)
    {
        CHECK(Count > 0);
    }
}

TEST_CASE("Two scenes in one folder have different references, and each names its scene")
{
    MAuthoringTestProject Project;
    MSceneDocument& Document = *Project.Document;
    REQUIRE(Document.SaveAs("North").IsOk());
    CHECK(Document.GetReference() == "Scenes/North");
    REQUIRE(Document.SaveAs("South").IsOk());
    CHECK(Document.GetReference() == "Scenes/South");
    CHECK(LPathLibrary::Normalize(MSceneDocument::GetSceneFile(Document.GetContentDirectory(), Document.GetReference()))
        == LPathLibrary::Normalize(Document.GetSceneFile()));
}
