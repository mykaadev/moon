#include "ContentChecks/Library/FPhysics3DContentCheck.h"
#include "MAuthoringTestProject.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"

// A project whose module Kit has the data file Values, and the prefab Tile made of the project's Rock
class MModuleContentProject final
{
public: // Functions
    /** Constructor */
    MModuleContentProject()
    {
        const FString Values = FPath::Combine(Project.ModuleContent, "Data/Values.toml");
        REQUIRE(FFileSystem::WriteTextFile(Values, "Speed = 3\n").IsOk());
        ValuesId = MAuthoringTestProject::WriteMeta(Values, "Data");

        const FString Tile = FPath::Combine(Project.ModuleContent, "Prefabs/Tile");
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(Tile)).IsOk());
        REQUIRE(FFileSystem::CopyDirectory(FPath::GetDirectory(Project.GetPrefabFile("Rock")), Tile).IsOk());
        const FString TileFile = FPath::Combine(Tile, "Tile.prefab");
        REQUIRE(FFileSystem::Move(FPath::Combine(Tile, "Rock.prefab"), TileFile).IsOk());
        REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Tile, "Rock.prefab.meta")).IsOk());
        TileId = MAuthoringTestProject::WriteMeta(TileFile, "Prefab");
        Project.ReadContentAgain();
        Files = ReadModule();
    }

    /** The text of each file of the module, by its path */
    [[nodiscard]] TMap<FString, FString> ReadModule() const
    {
        TMap<FString, FString> Texts;
        for (const FString& File : *FFileSystem::ListFiles(Project.ModuleContent, true))
        {
            Texts.Add(File, *FFileSystem::ReadTextFile(File));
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
    const MEntity Tile = Kit.Project.Place("Tile");
    Tile.EditComponent<FSpriteComponent>().Tint = MAuthoringTestProject::Red;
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
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Kit.Project.Directory, "Saved/Deleted")));
}

TEST_CASE("Duplicating a module's asset makes a copy in the same folder of the project, which can change")
{
    MModuleContentProject Kit;
    const TResult<FCommandResult> Values = Kit.Project.Run("asset.duplicate Values");
    REQUIRE(Values.IsOk());
    REQUIRE(Kit.Project.Rescanned.IsOk());
    const FAssetEntry* const Copy = Kit.Project.Registry->FindAsset(FAssetId{Values->Asset});
    REQUIRE(Copy != nullptr);
    CHECK(Copy->Id != Kit.ValuesId);
    CHECK(Kit.Project.Registry->GetDisplayPath(*Copy) == "Content/Data/Values");
    CHECK(*FFileSystem::ReadTextFile(Copy->SourcePath) == "Speed = 3\n");

    // The project's copy is now the one found by name
    CHECK(Kit.Project.Run("asset.rename Values --name=Own").IsOk());
    CHECK(Kit.Project.Run("asset.duplicate Kit/Data/Values").IsOk());

    const TResult<FCommandResult> Tile = Kit.Project.Run("asset.duplicate Tile");
    REQUIRE(Tile.IsOk());
    const FAssetEntry* const TileCopy = Kit.Project.Registry->FindAsset(FAssetId{Tile->Asset});
    REQUIRE(TileCopy != nullptr);
    CHECK(Kit.Project.Registry->GetDisplayPath(*TileCopy) == "Content/Prefabs/Tile");
    CHECK(Kit.Project.Run("prefab.edit Tile").IsOk());
    CHECK(Kit.Project.Document->GetAssetId() == TileCopy->Id);
    CHECK(Kit.ReadModule() == Kit.Files);
}

TEST_CASE("A folder may be given as people see it, starting with Content")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("asset.create Table --folder=Content/Data").IsOk());
    CHECK(FFileSystem::IsFile(FPath::Combine(Project.Content, "Data/Table.toml")));
    const TResult<FCommandResult> Moved = Project.Run("asset.move Table --folder=Content");
    REQUIRE(Moved.IsOk());
    CHECK(Moved->Message == "Moved Table to Content.");
    CHECK(FFileSystem::IsFile(FPath::Combine(Project.Content, "Table.toml")));

    // Nothing new goes into a module, and a project's folder with its name is given in full
    for (const FString& Line : {FString("asset.move Table --folder=Kit"), FString("asset.create Other --folder=Kit/Data")})
    {
        INFO(Line);
        const TResult<FCommandResult> Refused = Project.Run(Line);
        REQUIRE(Refused.IsError());
        CHECK(Refused.GetError().Message.Contains("belongs to the module Kit"));
    }
    CHECK(Project.Run("asset.move Table --folder=Content/Kit").IsOk());
    CHECK(FFileSystem::IsFile(FPath::Combine(Project.Content, "Kit/Table.toml")));
}

TEST_CASE("The assets of the engine's modules have their .meta, since no project makes one there, and work in the physics")
{
    const MRegistries& Linked = FTestRegistries::GetLinked();
    int32 Found = 0;
    const TResult<TArray<FString>> Modules = FFileSystem::ListDirectories(FPath::Combine(ENGINE_DIRECTORY, "Source/Engine"));
    REQUIRE(Modules.IsOk());
    for (const FString& Module : *Modules)
    {
        const FString Content = FPath::Combine(Module, "Content");
        if (!FFileSystem::IsDirectory(Content))
        {
            continue;
        }
        for (const FString& File : *FFileSystem::ListFiles(Content, true))
        {
            INFO(File);
            if (!FAssetMetaFile::IsMetaPath(File) && !FScene::IsObjectFile(File))
            {
                CHECK(FAssetMetaFile::Load(FAssetMetaFile::GetMetaPath(File)).IsOk());
                ++Found;
            }
        }
        const TResult<int32> Checked =
            FPhysics3DContentCheck::CheckFolder(Content, Linked.GetRegistry<MAssetTypes>(), Linked.GetRegistry<MComponentRegistry>());
        CHECK_MESSAGE(Checked.IsOk(), (Checked.IsError() ? Checked.GetError().Message : FString()));
    }
    CHECK(Found > 0);
}
