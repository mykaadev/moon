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
