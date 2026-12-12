#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/Data/FAssetMeta.h"
#include "Assets/FAssetsAssetKinds.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetKinds.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "SceneEditing/Library/FSceneCommands.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"

#include <doctest/doctest.h>

static constexpr FLogCategory LogAssetCommandTests{"AssetCommandTests"};

// A project folder with a sprite, a scene that uses it and the asset commands, as an editor has
class FAssetCommandTest final
{
public: // Functions
    FAssetCommandTest()
    {
        REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Content, "Sprites")).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Content, "Sprites/Ship.png"), "not a real picture").IsOk());
        REQUIRE(FAssetImporter::ImportNewFiles(Content, FTestRegistries::GetLinked().Get<MAssetKinds>()).IsOk());
        Rescan();
        FWorldCommands::Register(Commands, {.Types = &Types});
        FSceneCommands::Register(Commands,
            {.GetScene = [this]() -> MSceneDocument&
        {
            return Scene;
        },
                .Assets = Registry.Get(),
                .OnSceneAdded = [this]()
        {
            (void)FAssetImporter::ImportNewFiles(Content, FTestRegistries::GetLinked().Get<MAssetKinds>());
            Rescan();
        }});
        FAssetCommands::Register(Commands, GetContext());

        // The scene Arena: a ship whose sprite is the picture; then a new scene, so Arena is not the open one
        Run("entity.create --name=Ship");
        Run("component.add --entity=Ship --component=Sprite");
        Run(FString::Format("property.set --entity=Ship --path=Sprite.Texture --value=\"{}\"", GetShipId().ToString()));
        Run("scene.saveAs --name=Arena");
        Run("scene.new");
        REQUIRE(FFileSystem::WriteTextFile(
            ProjectFile, FString::Format("[Project]\nStartupScene = \"{}\"\n", Find("Scenes/Arena").Id.ToString()))
                .IsOk());
    }

    ~FAssetCommandTest() { (void)FFileSystem::DeleteDirectoryRecursively(Project); }

    FAssetCommandTest(const FAssetCommandTest&) = delete;
    FAssetCommandTest& operator=(const FAssetCommandTest&) = delete;

    /** What the commands use */
    [[nodiscard]] FAssetCommandContext GetContext()
    {
        return {.Assets = Registry.Get(),
            .Scene = &Scene,
            .Types = &Types,
            .ProjectFile = ProjectFile,
            .OnChanged = [this]()
        {
            Rescan();
        }};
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
        const TResult<FAssetEntry> Entry = Registry->Resolve(Path);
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
            TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().Get<MAssetKinds>());
            REQUIRE(Created.IsOk());
            Registry = Created.StealValue();
            return;
        }
        REQUIRE(Registry->Rescan().IsOk());
    }

public: // Variables
    FString Project =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    FString Content = FPath::Combine(Project, "Content");
    FString ProjectFile = FPath::Combine(Project, "Test.project");
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    MSceneDocument Scene{Transactions, Types, Content};
};

TEST_CASE("References to an asset are found in scenes and the project file, with their fields")
{
    FAssetCommandTest Test;
    const TArray<FAssetReference> Ship = FAssetCommands::FindReferences(Test.GetShipId(), Test.GetContext());
    REQUIRE(Ship.Num() == 1);
    CHECK(Ship[0].Where == "Content/Scenes/Arena \xE2\x80\xBA Ship");
    CHECK(Ship[0].Field == "Sprite.Texture");

    const FAssetEntry Arena = Test.Find("Scenes/Arena");
    CHECK(Ship[0].Holder == Arena.Id);
    const TArray<FAssetReference> Scene = FAssetCommands::FindReferences(Arena.Id, Test.GetContext());
    REQUIRE(Scene.Num() == 1);
    CHECK(Scene[0].Where == "Project Settings");
    CHECK(Scene[0].Field == "Project.StartupScene");
    CHECK(!Scene[0].Holder.IsValid());
    CHECK(FAssetCommands::FindDependencies(Arena.Id, Test.GetContext()) == TArray<FAssetId>{Test.GetShipId()});
}

TEST_CASE("Renaming and moving an asset keeps its id, so references still find it")
{
    FAssetCommandTest Test;
    const FAssetId Ship = Test.GetShipId();
    CHECK(Test.Run("asset.rename Sprites/Ship --name=Lander").Message == "Renamed Ship to Lander.");
    CHECK(Test.Find("Sprites/Lander.png").Id == Ship);
    CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Test.Content, "Sprites/Ship.png.meta")));

    Test.Run("asset.move --asset=Sprites/Lander.png --folder=Sprites/Ships");
    CHECK(Test.Find("Sprites/Ships/Lander.png").Id == Ship);
    CHECK(FAssetCommands::FindReferences(Ship, Test.GetContext()).Num() == 1);

    // A scene moves with its folder and objects, and keeps its id
    const FAssetId Arena = Test.Find("Scenes/Arena").Id;
    Test.Run("asset.rename --asset=Scenes/Arena --name=Crater");
    CHECK(Test.Find("Scenes/Crater/Crater.scene").Id == Arena);
    Test.Run("scene.open Crater");
    CHECK(Test.World->GetEntityCount() == 2);
    CHECK(Test.Fail("asset.delete Crater").Contains("Crater is the open scene"));
    CHECK(Test.Fail("scene.open Lander").Contains("No scene is named 'Lander'"));
    CHECK(Test.Fail(FString::Format("asset.rename --asset={} --name=Bad/Name", Ship.ToString())).Contains("slashes"));
}

TEST_CASE("A duplicate has a new id; a delete with references takes --force and keeps the files")
{
    FAssetCommandTest Test;
    Test.Run("asset.duplicate --asset=Sprites/Ship.png");
    const FAssetEntry Copy = Test.Find("Sprites/Ship_2.png");
    CHECK(Copy.Id != Test.GetShipId());
    Test.Run("asset.duplicate --asset=Scenes/Arena");

    // A name two assets share fails through a command too, and lists both
    Test.Run("asset.move Sprites/Ship_2.png --folder=Sprites/Copies");
    Test.Run("asset.rename Sprites/Copies/Ship_2 --name=Ship");
    const FString Ambiguous = Test.Fail("asset.delete Ship");
    CHECK(Ambiguous.Contains("Content/Sprites/Ship (texture)"));
    CHECK(Ambiguous.Contains("Content/Sprites/Copies/Ship (texture)"));
    CHECK(Test.Find("Sprites/Copies/Ship.png").Id == Copy.Id);
    Test.Run("asset.rename Sprites/Copies/Ship.png --name=Ship_2");
    Test.Run("asset.move Sprites/Copies/Ship_2 --folder=Sprites");
    CHECK(Test.Find("Scenes/Arena_2/Arena_2.scene").Id != Test.Find("Scenes/Arena").Id);

    CHECK(Test.Fail("asset.delete --asset=Sprites/Ship.png").Contains("2 references will break"));
    Test.Run("asset.delete --asset=Sprites/Ship_2.png");
    CHECK(FFileSystem::IsFile(FPath::Combine(Test.Project, "Saved/Deleted/Sprites/Ship_2.png.meta")));
    CHECK(Test.Run("asset.delete --asset=Sprites/Ship.png --force")
            .Message.Contains("2 references now point at nothing"));
    CHECK(Test.Fail("asset.rename --asset=Sprites/Ship.png --name=Other").Contains("No asset"));
}

TEST_CASE("A duplicated mesh keeps its import settings")
{
    FAssetCommandTest Test;
    const FString Rock = FPath::Combine(Test.Content, "Rock.glb");
    REQUIRE(FFileSystem::WriteTextFile(Rock, "not a real model").IsOk());
    const FAssetMeta Meta{.Id = FAssetId::New(), .Kind = "Mesh", .Import = {.bSelene = true}};
    REQUIRE(FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(Rock)).IsOk());
    Test.Rescan();
    Test.Run("asset.duplicate --asset=Rock.glb");
    const TResult<FAssetMeta> Copy = FAssetMetaFile::Load(FAssetMetaFile::GetMetaPath(Test.Find("Rock_2.glb").SourcePath));
    REQUIRE(Copy.IsOk());
    CHECK(Copy->Id != Meta.Id);
    CHECK(Copy->Import.bSelene);
}

TEST_CASE("A data asset is made from text, with its own id")
{
    FAssetCommandTest Test;
    MCommandArguments Arguments;
    Arguments.Set("name", "Ship").Set("folder", "Settings").Set("text", "[ShipGameSettings]\nMaxHealth = 250.0\n");
    const TResult<FCommandResult> Created = Test.Commands.Run("asset.create", Arguments, EChangeSource::Editor);
    REQUIRE(Created.IsOk());
    const FAssetEntry Entry = Test.Find("Settings/Ship.toml");
    CHECK(Entry.Id.Guid == Created->Asset);
    CHECK(Entry.Kind == FAssetsAssetKinds::Data);
    const TResult<FString> Text = FFileSystem::ReadTextFile(Entry.SourcePath);
    REQUIRE(Text.IsOk());
    CHECK(Text->Contains("MaxHealth = 250.0"));

    // A second file of that name goes beside it; text that is not TOML is refused
    CHECK(Test.Commands.Run("asset.create", Arguments, EChangeSource::Editor)->Asset != Entry.Id.Guid);
    CHECK(Test.Find("Settings/Ship_2.toml").Id.IsValid());
    Arguments.Set("text", "[Broken");
    const TResult<FCommandResult> Broken = Test.Commands.Run("asset.create", Arguments, EChangeSource::Editor);
    REQUIRE(Broken.IsError());
    CHECK(Broken.GetError().Message.Contains("not TOML"));
}

TEST_CASE("Importing copies a file into Content with a new id")
{
    FAssetCommandTest Test;
    const FString Outside = FPath::Combine(Test.Project, "Rock.png");
    REQUIRE(FFileSystem::WriteTextFile(Outside, "not a real picture").IsOk());
    CHECK(Test.Run(FString::Format("asset.import --file={} --folder=Sprites/Rocks", Outside))
              .Message
        == "Imported Rock (Texture).");
    CHECK(Test.Find("Sprites/Rocks/Rock.png").Id.IsValid());
    Test.Run(FString::Format("asset.import --file={} --folder=Sprites/Rocks", Outside));
    CHECK(Test.Find("Sprites/Rocks/Rock_2.png").Id != Test.Find("Sprites/Rocks/Rock.png").Id);
    CHECK(Test.Fail(FString::Format("asset.import --file={}", Test.ProjectFile)).Contains("not a kind of file"));
    CHECK(Test.Fail(FString::Format("asset.import --file={} --folder=../Outside", Outside))
            .Contains("not a folder in Content"));
}
