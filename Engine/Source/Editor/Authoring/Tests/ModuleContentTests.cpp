#include "Authoring/ContentChecks/Libraries/LPhysics3DContentCheckLibrary.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "World/Components/CSpriteComponent.h"
#include "MAuthoringTestProject.h"

// A project with module Kit's data file Values and the prefab Tile
class MModuleContentProject final
{
public: // Functions
    /** Constructor */
    MModuleContentProject()
    {
        ValuesId = MAuthoringTestProject::WriteAsset(LPathLibrary::Combine(Project.ModuleContent, "Data/Values.asset"), "Data", "Speed = 3\n");

        // The prefab Tile holds the objects of Rock under an id of its own
        const TResult<TArray<FString>> Rock = LSceneLibrary::ReadObjectTexts(MAuthoringTestProject::GetEntities(Project.GetPrefabFile("Rock")));
        REQUIRE(Rock.IsOk());
        const TResult<FAssetId> Tile = LSceneLibrary::CreateFile(LPathLibrary::Combine(Project.ModuleContent, "Prefabs/Tile.asset"), FWorldAssetTypes::Prefab, Project.ModuleContent, *Rock);
        REQUIRE(Tile.IsOk());
        TileId = *Tile;
        Project.ReadContentAgain();
        Files = ReadModule();
    }

    /** The text of each file of the module, by its path */
    [[nodiscard]] TMap<FString, FString> ReadModule() const
    {
        TMap<FString, FString> Texts;
        for (const FString& File : *LFileSystemLibrary::ListFiles(Project.ModuleContent, true))
        {
            Texts.Add(File, *LFileSystemLibrary::ReadTextFile(File));
        }
        return Texts;
    }

public: // Variables
    /** The project */
    MAuthoringTestProject Project;

    /** The module's data file */
    FAssetId ValuesId;

    /** The module's prefab */
    FAssetId TileId;

    /** The module's files as they were at first */
    TMap<FString, FString> Files;
};

TEST_CASE("No command changes a module's files, and each says how to get a copy that can change")
{
    MModuleContentProject Kit;
    const FEntity Tile = Kit.Project.Place("Tile");
    Tile.EditComponent<CSpriteComponent>().Tint = MAuthoringTestProject::Red;
    for (const FString& Line : {FString("asset.rename Values --name=Other"), FString("asset.move Values --folder=Data"),
             FString("asset.delete Values --force"), FString("asset.delete Tile --force"), FString("prefab.edit Tile"),
             FString::Format("prefab.apply --entity=#{}", Tile.GetNumber())})
    {
        INFO(Line);
        const TResult<FCommandResult> Refused = Kit.Project.Run(Line);
        REQUIRE(Refused.IsError());
        CHECK(Refused.GetError().Message.Contains("belongs to the module Kit. Duplicate it to change it."));
    }
    CHECK(Kit.ReadModule() == Kit.Files);
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Kit.Project.Directory, "Saved/Deleted")));
}

TEST_CASE("The assets of the engine's modules are asset files, since no project converts them, and work in the physics")
{
    const MRegistries& Linked = FTestRegistries::GetLinked();
    int32 Found = 0;
    TArray<FString> Modules;
    for (const char* const Group : {"Source/Engine", "Source/Features"})
    {
        const TResult<TArray<FString>> InGroup = LFileSystemLibrary::ListDirectories(LPathLibrary::Combine(ENGINE_DIRECTORY, Group));
        REQUIRE(InGroup.IsOk());
        Modules.Append(*InGroup);
    }
    for (const FString& Module : Modules)
    {
        const FString Content = LPathLibrary::Combine(Module, "Content");
        if (!LFileSystemLibrary::IsDirectory(Content))
        {
            continue;
        }
        for (const FString& File : *LFileSystemLibrary::ListFiles(Content, true))
        {
            // An asset file, or an entity file in the folder of a scene's or prefab's id
            INFO(File);
            if (LSceneLibrary::IsEntityFile(File))
            {
                CHECK(LSceneLibrary::GetOwner(File).IsValid());
                continue;
            }
            CHECK(LAssetFileLibrary::IsAssetPath(File));
            CHECK(LAssetFileLibrary::LoadMeta(File).IsOk());
            ++Found;
        }
        const TResult<int32> Checked =
            LPhysics3DContentCheckLibrary::CheckFolder(Content, Linked.GetRegistry<MAssetTypeRegistry>(), Linked.GetRegistry<MComponentRegistry>());
        CHECK_MESSAGE(Checked.IsOk(), (Checked.IsError() ? Checked.GetError().Message : FString()));
    }
    CHECK(Found > 0);
}
