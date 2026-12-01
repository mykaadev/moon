#include "AssetCommands.h"
#include "AssetImporter.h"
#include "AssetMeta.h"
#include "AssetRegistry.h"
#include "Commands.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "LevelDocument.h"
#include "Transactions.h"
#include "World/ComponentRegistry.h"
#include "WorldCommands.h"

#include <doctest/doctest.h>

static constexpr FLogCategory LogAssetCommandTests{"AssetCommandTests"};

// A project folder with a sprite, a level that uses it and the asset commands, as an editor has
class FAssetCommandTest final
{
public: // Functions
    FAssetCommandTest()
    {
        REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Content, "Sprites")).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Content, "Sprites/Ship.png"), "not a real picture").IsOk());
        REQUIRE(FAssetImporter::ImportNewFiles(Content).IsOk());
        Rescan();
        FWorldCommands::Register(Commands, {.Types = &Types});
        FLevelCommands::Register(Commands, Level, {}, [this]()
            { (void)FAssetImporter::ImportNewFiles(Content); Rescan(); });
        FAssetCommands::Register(Commands, GetContext());

        // The level Arena: a ship whose sprite is the picture; then a new level, so Arena is not the open one
        Run("entity.create --name=Ship");
        Run("component.add --entity=Ship --component=Sprite");
        Run(FString::Format("property.set --entity=Ship --path=Sprite.Texture --value=\"{}\"", GetShipId().ToString()));
        Run("level.saveAs --name=Arena");
        Run("level.new");
        REQUIRE(FFileSystem::WriteTextFile(ProjectFile, FString::Format("[Project]\nStartupLevel = \"{}\"\n", Find("Levels/Arena").Id.ToString())).IsOk());
    }

    ~FAssetCommandTest() { (void)FFileSystem::DeleteDirectoryRecursively(Project); }

    FAssetCommandTest(const FAssetCommandTest&) = delete;
    FAssetCommandTest& operator=(const FAssetCommandTest&) = delete;

    /** What the commands use */
    [[nodiscard]] FAssetCommandContext GetContext()
    {
        return {.Assets = Registry.Get(), .Level = &Level, .Types = &Types, .ProjectFile = ProjectFile, .OnChanged = [this]()
            { Rescan(); }};
    }

    /** Runs Line and checks that it worked */
    FCommandResult Run(FStringView Line)
    {
        TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        if (Result.IsError())
        {
            FLog::Error(LogAssetCommandTests, "{}: {}", Line, Result.GetError().Message);
        }
        REQUIRE(Result.IsOk());
        return *Result;
    }

    /** The error that Line gives */
    FString Fail(FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        INFO(Line);
        REQUIRE(Result.IsError());
        return Result.GetError().Message;
    }

    /** The asset at Path in Content */
    [[nodiscard]] FAssetEntry Find(FStringView Path) const
    {
        const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(Path, *Registry);
        INFO(Path);
        REQUIRE(Entry.IsOk());
        return *Entry;
    }

    /** The picture's id */
    [[nodiscard]] FAssetId GetShipId() const { return Find("Sprites/Ship.png").Id; }

    /** Scans the content folder again */
    void Rescan()
    {
        if (!Registry.IsValid())
        {
            TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content);
            REQUIRE(Created.IsOk());
            Registry = Created.StealValue();
            return;
        }
        REQUIRE(Registry->Rescan().IsOk());
    }

public: // Variables
    FString Project = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    FString Content = FPath::Combine(Project, "Content");
    FString ProjectFile = FPath::Combine(Project, "Test.project");
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    MLevelDocument Level{Transactions, Types, Content};
};

TEST_CASE("References to an asset are found in levels and the project file, with their fields")
{
    FAssetCommandTest Test;
    const TArray<FAssetReference> Ship = FAssetCommands::FindReferences(Test.GetShipId(), Test.GetContext());
    REQUIRE(Ship.Num() == 1);
    CHECK(Ship[0].Where == "Levels/Arena \xE2\x80\xBA Ship");
    CHECK(Ship[0].Field == "Sprite.Texture");

    const FAssetEntry Arena = Test.Find("Levels/Arena");
    const TArray<FAssetReference> Level = FAssetCommands::FindReferences(Arena.Id, Test.GetContext());
    REQUIRE(Level.Num() == 1);
    CHECK(Level[0].Where == "Test.project");
    CHECK(Level[0].Field == "Project.StartupLevel");
    CHECK(FAssetCommands::FindDependencies(Arena.Id, Test.GetContext()) == TArray<FAssetId>{Test.GetShipId()});
}

TEST_CASE("Renaming and moving an asset keeps its id, so references still find it")
{
    FAssetCommandTest Test;
    const FAssetId Ship = Test.GetShipId();
    CHECK(Test.Run("asset.rename --asset=Sprites/Ship.png --name=Lander").Message.Contains("keeps its id"));
    CHECK(Test.Find("Sprites/Lander.png").Id == Ship);
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Test.Content, "Sprites/Ship.png.meta")));

    Test.Run("asset.move --asset=Sprites/Lander.png --folder=Sprites/Ships");
    CHECK(Test.Find("Sprites/Ships/Lander.png").Id == Ship);
    CHECK(FAssetCommands::FindReferences(Ship, Test.GetContext()).Num() == 1);

    // A level moves with its folder and objects, and keeps its id
    const FAssetId Arena = Test.Find("Levels/Arena").Id;
    Test.Run("asset.rename --asset=Levels/Arena --name=Crater");
    CHECK(Test.Find("Levels/Crater/Crater.level").Id == Arena);
    Test.Run("level.open --level=Levels/Crater");
    CHECK(Test.World->GetEntityCount() == 2);
    CHECK(Test.Fail("asset.delete --asset=Levels/Crater").Contains("open level"));
    CHECK(Test.Fail(FString::Format("asset.rename --asset={} --name=Bad/Name", Ship.ToString())).Contains("slashes"));
}

TEST_CASE("A duplicate has a new id; a delete with references takes --force and keeps the files")
{
    FAssetCommandTest Test;
    Test.Run("asset.duplicate --asset=Sprites/Ship.png");
    const FAssetEntry Copy = Test.Find("Sprites/Ship_2.png");
    CHECK(Copy.Id != Test.GetShipId());
    Test.Run("asset.duplicate --asset=Levels/Arena");
    CHECK(Test.Find("Levels/Arena_2/Arena_2.level").Id != Test.Find("Levels/Arena").Id);

    CHECK(Test.Fail("asset.delete --asset=Sprites/Ship.png").Contains("2 references will break"));
    Test.Run("asset.delete --asset=Sprites/Ship_2.png");
    CHECK(FFileSystem::IsFile(FPath::Combine(Test.Project, "Saved/Deleted/Sprites/Ship_2.png.meta")));
    CHECK(Test.Run("asset.delete --asset=Sprites/Ship.png --force").Message.Contains("2 references now point at nothing"));
    CHECK(Test.Fail("asset.rename --asset=Sprites/Ship.png --name=Other").Contains("No asset"));
}

TEST_CASE("Importing copies a file into Content with a new id")
{
    FAssetCommandTest Test;
    const FString Outside = FPath::Combine(Test.Project, "Rock.png");
    REQUIRE(FFileSystem::WriteTextFile(Outside, "not a real picture").IsOk());
    CHECK(Test.Run(FString::Format("asset.import --file={} --folder=Sprites/Rocks", Outside)).Message.Contains("as Texture"));
    CHECK(Test.Find("Sprites/Rocks/Rock.png").Id.IsValid());
    Test.Run(FString::Format("asset.import --file={} --folder=Sprites/Rocks", Outside));
    CHECK(Test.Find("Sprites/Rocks/Rock_2.png").Id != Test.Find("Sprites/Rocks/Rock.png").Id);
    CHECK(Test.Fail(FString::Format("asset.import --file={}", Test.ProjectFile)).Contains("not a kind of file"));
    CHECK(Test.Fail(FString::Format("asset.import --file={} --folder=../Outside", Outside)).Contains("not a folder in Content"));
}
