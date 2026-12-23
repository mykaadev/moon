#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "SaveGame/MSaveGames.h"
#include "SaveGameTestTypes.h"

#include <doctest/doctest.h>

// Helpers for the tests in this file
class FSaveGameTest final
{
public: // Functions
    FSaveGameTest() = delete;

    /** Saves a struct with an array and reads it back */
    static void CheckRoundTrip(MSaveGames& Saves)
    {
        FTestSave Before;
        Before.Level = 7;
        Before.SaveGame = "[Values]\nLevel = 3";
        FTestSavedItem Item;
        Item.Name = "Lamp";
        Item.Count = 2;
        Before.Items.Add(Item);
        CHECK_FALSE(Saves.Exists("Slot"));
        REQUIRE(Saves.Save("Slot", Before).IsOk());
        CHECK(Saves.Exists("Slot"));

        FTestSave After;
        const TResult<bool> Loaded = Saves.Load("Slot", After);
        REQUIRE(Loaded.IsOk());
        CHECK(*Loaded);
        CHECK(After.Level == 7);
        CHECK(After.SaveGame == Before.SaveGame);
        REQUIRE(After.Items.Num() == 1);
        CHECK(After.Items[0].Name == "Lamp");
        CHECK(After.Items[0].Count == 2);
    }

    /** The message of a load of the slot Slot, which must fail */
    [[nodiscard]] static FString GetError(const MSaveGames& Saves, FStringView Slot)
    {
        FTestSave Save;
        const TResult<bool> Loaded = Saves.Load(Slot, Save);
        REQUIRE(Loaded.IsError());
        return Loaded.GetError().Message;
    }
};

TEST_CASE("A save keeps its values in memory and in a file, and an empty slot holds nothing")
{
    MSaveGames InMemory = MSaveGames(FString());
    FSaveGameTest::CheckRoundTrip(InMemory);

    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    MSaveGames InFiles = MSaveGames(Directory);
    FSaveGameTest::CheckRoundTrip(InFiles);
    FTestSave Save;
    CHECK(InFiles.Load("Empty", Save).GetValue() == false);
    CHECK(Save.Level == 1);
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A save that cannot be read says why")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    MSaveGames Saves = MSaveGames(Directory);
    const auto Write = [&Directory](FStringView Text)
    {
        REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Directory, "Slot.sav"), Text).IsOk());
    };
    Write("[SaveGame]\nType = \n");
    CHECK(FSaveGameTest::GetError(Saves, "Slot").StartsWith("The save 'Slot' cannot be read: The text is not TOML: line 2: "));
    Write("[Values]\nLevel = 2\n");
    CHECK(FSaveGameTest::GetError(Saves, "Slot") == "The save 'Slot' cannot be read: There is no table [SaveGame].");
    Write("SaveGame = 1\n");
    CHECK(FSaveGameTest::GetError(Saves, "Slot") == "The save 'Slot' cannot be read: There is no table [SaveGame].");
    Write("[SaveGame]\nType = \"FTestSave\"\n");
    CHECK(FSaveGameTest::GetError(Saves, "Slot") == "The save 'Slot': There is no table [Values].");
    Write("[SaveGame]\n[Values]\n");
    CHECK(FSaveGameTest::GetError(Saves, "Slot") == "The save 'Slot' holds a save of no type, not a FTestSave.");
    Write("[SaveGame]\nType = \"FTestSave\"\n[Values]\nLevel = \"two\"\n");
    CHECK(FSaveGameTest::GetError(Saves, "Slot").StartsWith("The save 'Slot': Level "));

    REQUIRE(Saves.Save("Slot", FTestOtherSave()).IsOk());
    CHECK(FSaveGameTest::GetError(Saves, "Slot") == "The save 'Slot' holds a FTestOtherSave, not a FTestSave.");
    CHECK(FSaveGameTest::GetError(Saves, "No/Slot").Contains("is not a save slot name"));
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}
