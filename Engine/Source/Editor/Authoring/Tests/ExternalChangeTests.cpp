
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"

// The scene Arena with three sprites, open, whose files a test changes as another program would
struct FOpenArena final
{
    /** Constructor */
    FOpenArena()
    {
        Lamp = MAuthoringTestProject::AddSprite(*Project.World, "Lamp", MAuthoringTestProject::Gray).GetId();
        Door = MAuthoringTestProject::AddSprite(*Project.World, "Door", MAuthoringTestProject::Gray).GetId();
        Wall = MAuthoringTestProject::AddSprite(*Project.World, "Wall", MAuthoringTestProject::Gray).GetId();
        REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    }

    /** Writes the tint of the object Id into its file beside the open scene */
    void TintOnDisk(FEntityId Id, FStringView Tint) const
    {
        Project.WriteObject(Id, Read(Id).Replace("#808080FF", Tint));
    }

    /** The text of the object Id in the scene's file */
    [[nodiscard]] FString Read(FEntityId Id) const { return Project.ReadObject(Id); }

    /** The project */
    MAuthoringTestProject Project;

    /** The ids of the sprites */
    FEntityId Lamp;
    FEntityId Door;
    FEntityId Wall;
};

TEST_CASE("Saving is refused when an edited object's file changed on disk, and writes nothing")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    REQUIRE(Project.Run("property.set --entity=Door --path=Sprite.Size --value=[9, 9]").IsOk());
    Arena.TintOnDisk(Arena.Lamp, "#00FF00FF");
    const FString LampText = Arena.Read(Arena.Lamp);
    const FString DoorText = Arena.Read(Arena.Door);

    const TResult<FCommandResult> Saved = Project.Run("file.saveAll");
    REQUIRE(Saved.IsError());
    CHECK(Saved.GetError().Message.Contains("Lamp"));
    CHECK_FALSE(Saved.GetError().Message.Contains("Wall"));
    CHECK(Arena.Read(Arena.Lamp) == LampText);
    CHECK(Arena.Read(Arena.Door) == DoorText);
    CHECK(Project.Document->GetUnsavedCount() == 2);

    // Opened again, the scene has the other program's change and saves as before
    REQUIRE(Project.Run("scene.open Arena --discard").IsOk());
    CHECK(Project.World->FindById(Arena.Lamp).GetComponent<CSpriteComponent>().Tint == FColor::Green());
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    CHECK(Project.Run("file.saveAll").IsOk());
}

TEST_CASE("A forced save writes the edited objects over the changed files and takes every other change from disk")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    Arena.TintOnDisk(Arena.Lamp, "#00FF00FF");
    Arena.TintOnDisk(Arena.Door, "#00FF00FF");
    Project.WriteObject(Arena.Wall, "");
    const FEntityId Added = FEntityId::New();
    Project.WriteObject(Added, FString::Format("[Object]\nId = \"{}\"\nName = \"Window\"\nFormat = 1\n", Added.ToString()));
    REQUIRE(Project.Run("file.saveAll").IsError());

    REQUIRE(Project.Run("file.saveAll --force").IsOk());
    const CSpriteComponent& Lamp = Project.World->FindById(Arena.Lamp).GetComponent<CSpriteComponent>();
    CHECK(Lamp.Size == FVector2(9.0f, 9.0f));
    CHECK(Lamp.Tint == MAuthoringTestProject::Gray);
    CHECK(Project.World->FindById(Arena.Door).GetComponent<CSpriteComponent>().Tint == FColor::Green());
    CHECK_FALSE(Project.World->FindById(Arena.Wall).IsValid());
    CHECK(Project.World->FindById(Added).GetName() == "Window");
    CHECK(Arena.Read(Arena.Door).Contains("#00FF00FF"));
    CHECK(Project.ReadObject(Arena.Wall).IsEmpty());
    CHECK(Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("An object deleted here and changed on disk is not deleted without a word")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    REQUIRE(Project.Run("entity.delete --entities=Lamp").IsOk());
    Arena.TintOnDisk(Arena.Lamp, "#00FF00FF");
    REQUIRE(Project.Run("file.saveAll").IsError());
    CHECK_FALSE(Project.ReadObject(Arena.Lamp).IsEmpty());
    REQUIRE(Project.Run("file.saveAll --force").IsOk());
    CHECK(Project.ReadObject(Arena.Lamp).IsEmpty());
}

TEST_CASE("A forced save of a scene whose file is gone writes the whole scene again, with its id")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    const FAssetId Id = Project.Document->GetAssetId();
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    REQUIRE(LFileSystemLibrary::DeleteFile(Project.Document->GetSceneFile()).IsOk());
    REQUIRE(Project.Run("file.saveAll").IsError());
    REQUIRE(Project.Run("file.saveAll --force").IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
    Project.Reopen();
    CHECK(Project.Document->GetAssetId() == Id);
    CHECK(Project.World->FindById(Arena.Lamp).GetComponent<CSpriteComponent>().Size == FVector2(9.0f, 9.0f));
    CHECK(Project.World->FindById(Arena.Wall).IsValid());
}

TEST_CASE("The switches of scenes and entities take every word for on and off")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    REQUIRE(Project.Run("entity.setActive --entity=Lamp --active=off").IsOk());
    CHECK_FALSE(Project.World->FindById(Arena.Lamp).IsActiveSelf());
    CHECK(Project.Run("entity.setActive --entity=Lamp --active=dim").IsError());
    CHECK(Project.Run("scene.open Arena --discard=no").IsError());
    REQUIRE(Project.Run("scene.open Arena --discard=yes").IsOk());
    CHECK(Project.World->FindById(Arena.Lamp).IsActiveSelf());

    // Over a file that another program changed
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    Arena.TintOnDisk(Arena.Lamp, "#00FF00FF");
    CHECK(Project.Run("file.saveAll --force=0").IsError());
    CHECK(Project.Run("file.saveAll --force=1").IsOk());
}

TEST_CASE("Files written by hand, the document's own saves and equal texts are no change from outside")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;

    // The same values in another form, as a person or a line-ending conversion leaves them
    const FString Lamp = Arena.Read(Arena.Lamp);
    Project.WriteObject(Arena.Lamp, Lamp.Replace("[Object]\n", "[Object]\n# The lamp\n").Replace("\n", "\r\n"));
    Project.Reopen();
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[8, 8]").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());

    // Another program made the same edit first
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[7, 7]").IsOk());
    const FString SameEdit = Arena.Read(Arena.Lamp).Replace("[8.0, 8.0]", "[7.0, 7.0]");
    Project.WriteObject(Arena.Lamp, SameEdit);
    CHECK(Project.Run("file.saveAll").IsOk());
}

TEST_CASE("A document knows its own saves from what another program changes in its folder")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    const FString Folder = MAuthoringTestProject::GetEntities(Project.Document->GetSceneFile());
    const auto IsChanged = [&Project, &Folder](FEntityId Id)
    {
        return Project.Document->IsChangedOnDisk(LSceneLibrary::GetEntityFile(Folder, Id));
    };
    CHECK_FALSE(IsChanged(Arena.Lamp));
    CHECK_FALSE(IsChanged(FEntityId::New()));

    // The size stays the same, so only the time tells
    Arena.TintOnDisk(Arena.Lamp, "#00FF00FF");
    CHECK(IsChanged(Arena.Lamp));
    CHECK_FALSE(IsChanged(Arena.Door));

    // Written back, it holds again what the document knows
    Project.WriteObject(Arena.Lamp, Arena.Read(Arena.Lamp).Replace("#00FF00FF", "#808080FF"));
    CHECK_FALSE(IsChanged(Arena.Lamp));

    REQUIRE(LFileSystemLibrary::DeleteFile(LSceneLibrary::GetEntityFile(Folder, Arena.Wall)).IsOk());
    CHECK(IsChanged(Arena.Wall));
    const FEntityId New = FEntityId::New();
    REQUIRE(LFileSystemLibrary::WriteTextFile(LSceneLibrary::GetEntityFile(Folder, New),
        Arena.Read(Arena.Door).Replace(Arena.Door.ToString(), New.ToString()))
            .IsOk());
    CHECK(IsChanged(New));

    // Opened again, what the other program wrote is known
    REQUIRE(Project.Document->Open(FString(Project.Document->GetSceneFile())).IsOk());
    CHECK_FALSE(IsChanged(Arena.Wall));
    CHECK_FALSE(IsChanged(New));
    Arena.TintOnDisk(Arena.Door, "#00FF00FF");
    CHECK(IsChanged(Arena.Door));
}
