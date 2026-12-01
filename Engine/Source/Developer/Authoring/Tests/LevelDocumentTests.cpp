#include "Commands.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "LevelDocument.h"
#include "Transactions.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/Level.h"
#include "WorldCommands.h"

#include <doctest/doctest.h>

// A content folder with a level document and the commands, as an editor has
class FLevelDocumentTest final
{
public: // Functions
    FLevelDocumentTest()
    {
        REQUIRE(FFileSystem::CreateDirectories(Content).IsOk());
        FWorldCommands::Register(Commands,
            {
                .Types = &Types,
                .GetSelection = [this]()
                { return Selection; },
                .Select = [this](FEntity Entity)
                { Selection = Entity; },
            });
        FLevelCommands::Register(Commands, Level, {});
    }

    ~FLevelDocumentTest() { (void)FFileSystem::DeleteDirectoryRecursively(Content); }

    FLevelDocumentTest(const FLevelDocumentTest&) = delete;
    FLevelDocumentTest& operator=(const FLevelDocumentTest&) = delete;

    /** Runs Line and checks that it worked */
    FCommandResult Run(FStringView Line)
    {
        TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        INFO(Line);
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

    /** The object files of the level Arena */
    [[nodiscard]] int32 CountObjectFiles() const
    {
        const TResult<TArray<FString>> Files = FFileSystem::ListFiles(FLevel::GetObjectsDirectory(MLevelDocument::GetLevelFile(Content, "Levels/Arena")));
        return Files.IsOk() ? Files->Num() : -1;
    }

public: // Variables
    FString Content = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};
    MLevelDocument Level{Transactions, Types, Content};
    FEntity Selection;
};

TEST_CASE("A level is saved with a name, then only its changed objects are written")
{
    FLevelDocumentTest Test;
    CHECK(Test.Level.IsUntitled());
    CHECK(Test.Level.GetName() == "Untitled");
    Test.Run("entity.create --name=Base");
    Test.Run("component.add --component=Sprite");
    Test.Run("entity.create --name=Rock");
    CHECK(Test.Level.GetUnsavedCount() == 2);
    CHECK(Test.Fail("file.saveAll").Contains("no file yet"));
    CHECK(Test.Fail("level.saveAs --name=9lives").Contains("cannot name a level"));

    Test.Run("level.saveAs --name=Arena");
    CHECK(Test.Level.GetName() == "Arena");
    CHECK(Test.Level.GetReference() == "Levels/Arena");
    CHECK(Test.Level.GetUnsavedCount() == 0);
    CHECK(Test.CountObjectFiles() == 2);
    CHECK(FFileSystem::IsFile(FPath::Combine(Test.Content, "Levels/Arena/Arena.level")));
    CHECK(Test.Level.ListLevels() == TArray<FString>{"Levels/Arena"});
    CHECK(Test.Fail("level.saveAs --name=Arena").Contains("exists already"));

    // A change writes one file; a deletion removes one; undo makes it unsaved again
    Test.Run("property.set --entity=Base --path=Sprite.DrawOrder --value=4");
    CHECK(Test.Level.GetUnsavedCount() == 1);
    CHECK(Test.Run("file.saveAll").Message.Contains("1 file"));
    CHECK(Test.Run("file.saveAll").Message.Contains("nothing to save"));
    Test.Run("entity.delete --entities=Rock");
    CHECK(Test.Level.GetUnsavedCount() == 1);
    Test.Run("file.saveAll");
    CHECK(Test.CountObjectFiles() == 1);
    REQUIRE(Test.Transactions.Undo());
    CHECK(Test.Level.GetUnsavedCount() == 1);
}

TEST_CASE("Opening a level replaces the world and the history, and unsaved changes need --discard")
{
    FLevelDocumentTest Test;
    const FEntity Base = Test.Run("entity.create --name=Base --location=[0, 300, 0]").Entity;
    const FEntityId BaseId = Base.GetId();
    Test.Run("entity.create --name=Flame --parent=Base");
    Test.Run("level.saveAs --name=Arena");
    Test.Run("entity.create --name=Stray");
    CHECK(Test.Fail("level.open --level=Levels/Arena").Contains("unsaved"));
    CHECK(Test.Fail("level.open --level=Levels/Nowhere --discard").Contains("no level file"));
    CHECK(Test.World->GetEntityCount() == 3);

    CHECK(Test.Run("level.open --level=Levels/Arena --discard").Message.Contains("2 entities"));
    CHECK(Test.World->GetEntityCount() == 3);
    CHECK(Test.Level.GetSettings().IsValid());

    // A level saved with its settings opens with them, and with no second settings object
    Test.Run("property.set --entity=World Settings --path=World Settings.Notes --value=\"Craters\"");
    Test.Run("file.saveAll");
    CHECK(Test.Run("level.open --level=Levels/Arena").Message.Contains("3 entities"));
    CHECK(Test.World->GetEntityCount() == 3);
    CHECK(Test.Level.GetSettings().Get<FLevelSettingsComponent>().Notes == "Craters");
    CHECK(Test.Level.GetUnsavedCount() == 0);
    CHECK(Test.Transactions.Num() == 0);
    CHECK(Test.Level.GetUnsavedCount() == 0);
    const FEntity Opened = Test.World->FindById(BaseId);
    REQUIRE(Opened.IsValid());
    CHECK(Opened.Get<FTransformComponent>().Local.Location == FVector{0.0f, 300.0f, 0.0f});
    CHECK(Test.World->Find("Flame").GetParent() == Opened);

    Test.Run("level.new");
    CHECK(Test.Level.IsUntitled());
    CHECK(Test.World->GetEntityCount() == 1);
    CHECK(Test.Level.GetSettings().Has<FLevelSettingsComponent>());
    CHECK(Test.Level.GetUnsavedCount() == 0);
}
