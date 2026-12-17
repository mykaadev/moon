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
        const FString Text = Read(Id).Replace("#808080FF", Tint);
        REQUIRE(FFileSystem::WriteTextFile(Project.GetObjectFile(Id), Text).IsOk());
    }

    /** The file of the object Id */
    [[nodiscard]] FString Read(FEntityId Id) const { return *FFileSystem::ReadTextFile(Project.GetObjectFile(Id)); }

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
    CHECK(Project.World->FindById(Arena.Lamp).GetComponent<FSpriteComponent>().Tint == FColor::Green());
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
    REQUIRE(FFileSystem::DeleteFile(Project.GetObjectFile(Arena.Wall)).IsOk());
    const FEntityId Added = FEntityId::New();
    REQUIRE(FFileSystem::WriteTextFile(Project.GetObjectFile(Added),
        FString::Format("[Object]\nId = \"{}\"\nName = \"Window\"\nFormat = 1\n", Added.ToString()))
            .IsOk());
    REQUIRE(Project.Run("file.saveAll").IsError());

    REQUIRE(Project.Run("file.saveAll --force").IsOk());
    const FSpriteComponent& Lamp = Project.World->FindById(Arena.Lamp).GetComponent<FSpriteComponent>();
    CHECK(Lamp.Size == FVector2(9.0f, 9.0f));
    CHECK(Lamp.Tint == MAuthoringTestProject::Gray);
    CHECK(Project.World->FindById(Arena.Door).GetComponent<FSpriteComponent>().Tint == FColor::Green());
    CHECK_FALSE(Project.World->FindById(Arena.Wall).IsValid());
    CHECK(Project.World->FindById(Added).GetName() == "Window");
    CHECK(Arena.Read(Arena.Door).Contains("#00FF00FF"));
    CHECK_FALSE(FFileSystem::Exists(Project.GetObjectFile(Arena.Wall)));
    CHECK(Project.Document->GetUnsavedCount() == 0);
}

TEST_CASE("An object deleted here and changed on disk is not deleted without a word")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    REQUIRE(Project.Run("entity.delete --entities=Lamp").IsOk());
    Arena.TintOnDisk(Arena.Lamp, "#00FF00FF");
    REQUIRE(Project.Run("file.saveAll").IsError());
    CHECK(FFileSystem::Exists(Project.GetObjectFile(Arena.Lamp)));
    REQUIRE(Project.Run("file.saveAll --force").IsOk());
    CHECK_FALSE(FFileSystem::Exists(Project.GetObjectFile(Arena.Lamp)));
}

TEST_CASE("A forced save of a scene whose files are gone writes the whole scene again, with its id")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;
    const FAssetId Id = Project.Document->GetAssetId();
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    REQUIRE(FFileSystem::DeleteDirectoryRecursively(FPath::GetDirectory(Project.Document->GetSceneFile())).IsOk());
    REQUIRE(Project.Run("file.saveAll").IsError());
    REQUIRE(Project.Run("file.saveAll --force").IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
    Project.Reopen();
    CHECK(Project.Document->GetAssetId() == Id);
    CHECK(Project.World->FindById(Arena.Lamp).GetComponent<FSpriteComponent>().Size == FVector2(9.0f, 9.0f));
    CHECK(Project.World->FindById(Arena.Wall).IsValid());
}

TEST_CASE("Files written by hand, the document's own saves and equal texts are no change from outside")
{
    FOpenArena Arena;
    MAuthoringTestProject& Project = Arena.Project;

    // The same values in another form, as a person or a line-ending conversion leaves them
    const FString LampFile = Project.GetObjectFile(Arena.Lamp);
    REQUIRE(FFileSystem::WriteTextFile(LampFile, FString("# The lamp\r\n") + Arena.Read(Arena.Lamp)).IsOk());
    Project.Reopen();
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[9, 9]").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[8, 8]").IsOk());
    REQUIRE(Project.Run("file.saveAll").IsOk());

    // Another program made the same edit first
    REQUIRE(Project.Run("property.set --entity=Lamp --path=Sprite.Size --value=[7, 7]").IsOk());
    const FString SameEdit = Arena.Read(Arena.Lamp).Replace("[8.0, 8.0]", "[7.0, 7.0]");
    REQUIRE(FFileSystem::WriteTextFile(LampFile, SameEdit).IsOk());
    CHECK(Project.Run("file.saveAll").IsOk());
}
