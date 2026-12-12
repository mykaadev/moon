#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetKinds.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "SceneEditing/Library/FSceneCommands.h"
#include "SceneEditing/Library/FSceneProblems.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Transactions/MTransactions.h"
#include "World/FWorldAssetKinds.h"

#include <doctest/doctest.h>

// A content folder with a scene document and the commands, as an editor has
class FSceneDocumentTest final
{
public: // Functions
    FSceneDocumentTest()
    {
        REQUIRE(FFileSystem::CreateDirectories(Content).IsOk());
        FWorldCommands::Register(Commands,
            {
                .Types = &Types,
                .GetSelection = [this]()
        {
            return Selection;
        },
                .Select = [this](MEntity Entity)
        {
            Selection = Entity;
        },
            });
        Rescan();
        FSceneCommands::Register(Commands,
            {.GetScene = [this]() -> MSceneDocument&
        {
            return Scene;
        },
                .Assets = Registry.Get(),
                .OnSceneAdded = [this]()
        {
            Rescan();
        }});
    }

    ~FSceneDocumentTest() { (void)FFileSystem::DeleteDirectoryRecursively(Content); }

    FSceneDocumentTest(const FSceneDocumentTest&) = delete;
    FSceneDocumentTest& operator=(const FSceneDocumentTest&) = delete;

    /** Runs Line and checks that it worked */
    FCommandResult Run(FStringView Line)
    {
        TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        INFO(Line);
        REQUIRE(Result.IsOk());
        return *Result;
    }

    /** Runs Line, which must work, and gives the entity it is about */
    MEntity RunEntity(FStringView Line)
    {
        return FWorldCommands::GetResultEntity(MTransactions::FromCommands(Commands).GetWorld(), Run(Line));
    }

    /** The error that Line gives */
    FString Fail(FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        INFO(Line);
        REQUIRE(Result.IsError());
        return Result.GetError().Message;
    }

    /** Scans the content folder again, giving new files their .meta files first */
    void Rescan()
    {
        REQUIRE(FAssetImporter::ImportNewFiles(Content, FTestRegistries::GetLinked().Get<MAssetKinds>()).IsOk());
        if (!Registry.IsValid())
        {
            TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().Get<MAssetKinds>());
            REQUIRE(Created.IsOk());
            Registry = Created.StealValue();
            return;
        }
        REQUIRE(Registry->Rescan().IsOk());
    }

    /** The object files of the scene Arena */
    [[nodiscard]] int32 CountObjectFiles() const
    {
        const TResult<TArray<FString>> Files =
            FFileSystem::ListFiles(FScene::GetObjectsDirectory(MSceneDocument::GetSceneFile(Content, "Scenes/Arena")));
        return Files.IsOk() ? Files->Num() : -1;
    }

public: // Variables
    FString Content =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    MSceneDocument Scene{Transactions, Types, Content};
    MEntity Selection;
};

TEST_CASE("A scene is saved with a name, then only its changed objects are written")
{
    FSceneDocumentTest Test;
    CHECK(Test.Scene.IsUntitled());
    CHECK(Test.Scene.GetName() == "Untitled");
    Test.Run("entity.create --name=Base");
    Test.Run("component.add --component=Sprite");
    Test.Run("entity.create --name=Rock");
    CHECK(Test.Scene.GetUnsavedCount() == 2);
    CHECK(Test.Fail("file.saveAll").Contains("no file yet"));
    CHECK(Test.Fail("scene.saveAs --name=9lives").Contains("cannot name a scene"));

    CHECK(!Test.Scene.GetAssetId().IsValid());
    const FString Picture = FPath::Combine(Test.Content, "Sky.png");
    REQUIRE(FFileSystem::WriteTextFile(Picture, "bytes").IsOk());
    Test.Run("scene.saveAs --name=Arena");
    CHECK(Test.Scene.GetName() == "Arena");
    // Save As makes the other new content files assets too
    CHECK(FFileSystem::IsFile(FAssetMetaFile::GetMetaPath(Picture)));
    const FAssetId Arena = Test.Registry->Resolve("Arena", FWorldAssetKinds::Scene)->Id;
    CHECK(Test.Scene.GetAssetId() == Arena);
    CHECK(Test.Scene.GetReference() == "Scenes/Arena");
    CHECK(Test.Scene.GetUnsavedCount() == 0);
    CHECK(Test.CountObjectFiles() == 2);
    CHECK(FFileSystem::IsFile(FPath::Combine(Test.Content, "Scenes/Arena/Arena.scene")));
    CHECK(Test.Fail("scene.saveAs --name=Arena").Contains("exists already"));

    // A change writes one file; a deletion removes one; undo makes it unsaved again
    Test.Run("property.set --entity=Base --path=Sprite.DrawOrder --value=4");
    CHECK(Test.Scene.GetUnsavedCount() == 1);
    CHECK(Test.Run("file.saveAll").Message.Contains("1 file"));
    CHECK(Test.Run("file.saveAll").Message.Contains("nothing to save"));
    Test.Run("entity.delete --entities=Rock");
    CHECK(Test.Scene.GetUnsavedCount() == 1);
    Test.Run("file.saveAll");
    CHECK(Test.CountObjectFiles() == 1);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Test.Scene.GetUnsavedCount() == 1);
}

TEST_CASE("Opening a scene replaces the world and the history, and unsaved changes need --discard")
{
    FSceneDocumentTest Test;
    const MEntity Base = Test.RunEntity("entity.create --name=Base --location=[0, 300, 0]");
    const FEntityId BaseId = Base.GetId();
    Test.Run("entity.create --name=Flame --parent=Base");
    Test.Run("scene.saveAs --name=Arena");
    Test.Run("entity.create --name=Stray");
    CHECK(Test.Fail("scene.open --scene=Scenes/Arena").Contains("unsaved"));
    CHECK(Test.Fail("scene.open --scene=Scenes/Nowhere --discard").Contains("No scene is named"));
    CHECK(Test.World->GetEntityCount() == 3);

    CHECK(Test.Run("scene.open --scene=Scenes/Arena --discard").Message.Contains("2 entities"));
    CHECK(Test.World->GetEntityCount() == 3);
    CHECK(Test.Scene.GetSettings().IsValid());

    // A scene saved with its settings opens with them, and with no second settings object
    Test.Run("property.set --entity=World Settings --path=World Settings.Notes --value=\"Craters\"");
    Test.Run("file.saveAll");
    CHECK(Test.Run("scene.open --scene=Scenes/Arena").Message.Contains("3 entities"));
    CHECK(Test.World->GetEntityCount() == 3);
    CHECK(Test.Scene.GetSettings().Get<FSceneSettingsComponent>().Notes == "Craters");
    CHECK(Test.Scene.GetUnsavedCount() == 0);
    CHECK(Test.Transactions.Num() == 0);
    CHECK(Test.Scene.GetUnsavedCount() == 0);
    const MEntity Opened = Test.World->FindById(BaseId);
    REQUIRE(Opened.IsValid());
    CHECK(Opened.Get<FTransformComponent>().Local.Location == FVector{0.0f, 300.0f, 0.0f});
    CHECK(Test.World->Find("Flame").GetParent() == Opened);

    Test.Run("scene.new");
    CHECK(Test.Scene.IsUntitled());
    CHECK(Test.World->GetEntityCount() == 1);
    CHECK(Test.Scene.GetSettings().Has<FSceneSettingsComponent>());
    CHECK(Test.Scene.GetUnsavedCount() == 0);
}

// A subsystem's settings for one scene, as a game registers them
struct MSTRUCT(DisplayName("Test Spawner")) FSceneDocumentTestSpawnerSettings final
{
    /** How many rocks it keeps */
    MPROPERTY(EditAnywhere)
    int32 Count = 3;
};

TEST_CASE("Scene settings live in World Settings, are saved with the scene, and an older scene gets their defaults")
{
    FSceneDocumentTest Test;
    Test.Run("entity.create --name=Base");
    Test.Run("scene.saveAs --name=Arena");

    // Registered after the scene was saved: the scene opens with the defaults, and nothing to save
    Test.Types.RegisterSceneSettings<FSceneDocumentTestSpawnerSettings>();
    Test.Run("scene.open --scene=Scenes/Arena");
    REQUIRE(Test.Scene.GetSettings().Has<FSceneDocumentTestSpawnerSettings>());
    CHECK(Test.Scene.GetUnsavedCount() == 0);
    CHECK(FScene::GetSettings<FSceneDocumentTestSpawnerSettings>(*Test.World).Count == 3);

    // Changed in World Settings, it is saved and read back
    Test.Run("property.set --entity=World Settings --path=Test Spawner.Count --value=5");
    Test.Run("file.saveAll");
    Test.Run("scene.open --scene=Scenes/Arena");
    CHECK(FScene::GetSettings<FSceneDocumentTestSpawnerSettings>(*Test.World).Count == 5);

    // It belongs to the scene, so no other entity takes it, and Add does not offer it
    CHECK(Test.Fail("component.add --entity=Base --component=Test Spawner").Contains("World Settings"));
    CHECK(Test.Fail("component.remove --entity=World Settings --component=Test Spawner").Contains("World Settings"));
}

TEST_CASE("Scene problems leave out generated entities, which point at data made in code")
{
    FSceneDocumentTest Test;
    const TUniquePtr<MAssetRegistry> Assets = MAssetRegistry::Create(Test.Content, FTestRegistries::GetLinked().Get<MAssetKinds>()).StealValue();
    const MEntity Authored = Test.World->CreateEntity("Authored");
    Authored.Add<FStaticMeshComponent>().Mesh = FAssetId::New();
    const MEntity Generated = Test.World->CreateEntity("Generated");
    Generated.Add<FGeneratedComponent>();
    Generated.Add<FStaticMeshComponent>().Mesh = FAssetId::New();
    const TArray<FSceneProblem> Problems = FSceneProblems::Find(*Test.World, Test.Types, *Assets);
    REQUIRE(Problems.Num() == 1);
    CHECK(Problems[0].Entity == Authored);
}

TEST_CASE("A scene or prefab file may have another name than its folder")
{
    FSceneDocumentTest Test;
    Test.Run("entity.create --name=Ship");
    Test.Run("scene.saveAs Arena");
    const FString Folder = FPath::Combine(Test.Content, "Scenes/Arena");
    REQUIRE(FFileSystem::Move(FPath::Combine(Folder, "Arena.scene"), FPath::Combine(Folder, "Harbor.scene")).IsOk());
    REQUIRE(FFileSystem::Move(FPath::Combine(Folder, "Arena.scene.meta"), FPath::Combine(Folder, "Harbor.scene.meta"))
            .IsOk());
    Test.Rescan();
    CHECK(Test.Run("scene.open Scenes/Arena --discard").Message.Contains("Opened the scene Harbor"));
    CHECK(Test.Run("scene.open Harbor --discard").Message.Contains("Opened the scene Harbor"));
    CHECK(Test.Scene.GetAssetId() == Test.Registry->Resolve("Harbor", FWorldAssetKinds::Scene)->Id);
}

TEST_CASE("Two scenes in one folder are two assets, each with its own path")
{
    FSceneDocumentTest Test;
    Test.Run("entity.create --name=Ship");
    Test.Run("scene.saveAs Arena");
    const FString Folder = FPath::Combine(Test.Content, "Scenes/Arena");
    REQUIRE(FFileSystem::CopyFile(FPath::Combine(Folder, "Arena.scene"), FPath::Combine(Folder, "Second.scene")).IsOk());
    Test.Rescan();

    TArray<FString> Paths;
    for (const FAssetEntry& Entry : Test.Registry->GetEntries(FWorldAssetKinds::Scene))
    {
        Paths.Add(Test.Registry->GetDisplayPath(Entry));
    }
    CHECK(Paths == TArray<FString>{"Content/Scenes/Arena", "Content/Scenes/Arena/Second"});
    CHECK(Test.Run("scene.open Content/Scenes/Arena/Second --discard").Message.Contains("Opened the scene Second"));
    CHECK(Test.Run("scene.open Content/Scenes/Arena --discard").Message.Contains("Opened the scene Arena"));
    CHECK(Test.Scene.GetAssetId() == Test.Registry->Resolve("Arena", FWorldAssetKinds::Scene)->Id);
    Test.Run("scene.new");
    CHECK(!Test.Scene.GetAssetId().IsValid());
}
