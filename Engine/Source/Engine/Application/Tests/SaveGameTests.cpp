#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "SaveGame/MSaveGames.h"

#include <doctest/doctest.h>

// A player's progress, as a game would save it
struct MSTRUCT() FTestProgress final
{
    MPROPERTY()
    int32 BestScore = 0;

    MPROPERTY()
    FString Pilot = "Nova";

    MPROPERTY(Transient)
    float SecondsPlayed = 0.0f;
};

// Another save type, which a slot of FTestProgress must not be read as
struct MSTRUCT() FTestOptions final
{
    MPROPERTY()
    float Volume = 1.0f;
};

TEST_CASE("A save slot keeps a struct's values on disk, and an empty slot loads nothing")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("SaveGameTests-{}", FGuid::NewGuid()));
    {
        MSaveGames Saves(Directory);
        FTestProgress Progress;
        CHECK(Saves.Load("Progress", Progress).GetValue() == false);
        CHECK_FALSE(Saves.Exists("Progress"));

        Progress.BestScore = 480;
        Progress.SecondsPlayed = 12.0f;
        REQUIRE(Saves.Save("Progress", Progress).IsOk());
        CHECK(FFileSystem::IsFile(FPath::Combine(Directory, "Progress.sav")));
    }

    // A new run reads what the last one saved; transient values are not kept
    MSaveGames Saves(Directory);
    FTestProgress Loaded;
    CHECK(Saves.Load("Progress", Loaded).GetValue() == true);
    CHECK(Loaded.BestScore == 480);
    CHECK(Loaded.Pilot == "Nova");
    CHECK(Loaded.SecondsPlayed == 0.0f);

    FTestOptions Options;
    CHECK(Saves.Load("Progress", Options).GetError().Message.Contains("not a FTestOptions"));
    CHECK(Saves.Save("../Escape", Loaded).IsError());

    REQUIRE(Saves.Delete("Progress").IsOk());
    CHECK_FALSE(Saves.Exists("Progress"));
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("Without a folder, save slots live in memory")
{
    MSaveGames Saves({});
    const FTestProgress Progress{.BestScore = 90};
    REQUIRE(Saves.Save("Progress", Progress).IsOk());
    FTestProgress Loaded;
    CHECK(Saves.Load("Progress", Loaded).GetValue() == true);
    CHECK(Loaded.BestScore == 90);
}
