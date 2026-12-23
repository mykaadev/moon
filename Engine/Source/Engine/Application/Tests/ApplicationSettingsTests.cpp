#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FTimeSettings.h"
#include "Application/Library/FApplicationSettings.h"
#include "Audio/Data/FAudioSettings.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Settings/MSettings.h"

#include <doctest/doctest.h>

// A released game with a folder of its player, deleted at the end
class MPlayerFolderTest final
{
public: // Functions
    /** Makes the folder */
    MPlayerFolderTest()
    {
        REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
        Desc.PlayerSettingsFile = FPath::Combine(Directory, "Settings.ini");
    }

    ~MPlayerFolderTest()
    {
        (void)FFileSystem::DeleteDirectoryRecursively(Directory);
    }

    MPlayerFolderTest(const MPlayerFolderTest&) = delete;
    MPlayerFolderTest& operator=(const MPlayerFolderTest&) = delete;

    /** Writes Text into the player's file */
    void Write(FStringView Text) const { REQUIRE(FFileSystem::WriteTextFile(Desc.PlayerSettingsFile, Text).IsOk()); }

    /** Starts the game: loads its files into Settings, then registers what the engine has */
    void Start(MSettings& Settings) const
    {
        FApplicationSettings::LoadFiles(Settings, Desc);
        Settings.Register<FAudioSettings>();
        Settings.Register<FTimeSettings>();
    }

    /** The file that a damaged one becomes */
    [[nodiscard]] FString GetAsideFile() const { return FPath::Combine(Directory, "Settings.damaged.ini"); }

public: // Variables
    /** The folder of the player */
    FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("PlayerFolderTest-{}", FGuid::NewGuid()));

    /** The game */
    FApplicationDesc Desc;
};

TEST_CASE("An option that a released game saves is there at the next start")
{
    const MPlayerFolderTest Player;
    {
        MSettings Settings;
        Player.Start(Settings);
        CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 1.0f);
        REQUIRE(Settings.SetAndSave("audio.MusicVolume", "0.5", ESettingLayer::User).IsOk());
    }
    MSettings Settings;
    Player.Start(Settings);
    CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 0.5f);
    CHECK(Settings.GetFile(ESettingLayer::User) == Player.Desc.PlayerSettingsFile);
}

TEST_CASE("The command line goes over the options of the player, and an automated run does not read them")
{
    MPlayerFolderTest Player;
    Player.Write("[audio]\nMusicVolume = 0.5\nUIVolume = 0.5\n");
    Player.Desc.CommandLine.AddArguments("-audio.UIVolume=0.25");
    MSettings Settings;
    Player.Start(Settings);
    CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 0.5f);
    CHECK(Settings.GetSettings<FAudioSettings>().UIVolume == 0.25f);

    Player.Desc.ExitAfterFrames = 10;
    MSettings Automated;
    Player.Start(Automated);
    CHECK(Automated.GetSettings<FAudioSettings>().MusicVolume == 1.0f);
    CHECK(Automated.GetFile(ESettingLayer::User).IsEmpty());
}

TEST_CASE("A damaged file of the player goes aside, and the game saves new options")
{
    const MPlayerFolderTest Player;
    for (const FStringView Damaged : {"[audio]\nMusicVolume = ", "\x01\xFF\x02 not a settings file"})
    {
        Player.Write(Damaged);
        MSettings Settings;
        Player.Start(Settings);
        CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 1.0f);
        CHECK(FFileSystem::ReadTextFile(Player.GetAsideFile()).GetValue() == Damaged);
        CHECK_FALSE(FFileSystem::Exists(Player.Desc.PlayerSettingsFile));

        REQUIRE(Settings.SetAndSave("audio.MusicVolume", "0.5", ESettingLayer::User).IsOk());
        CHECK(FFileSystem::ReadTextFile(Player.Desc.PlayerSettingsFile).GetValue().Contains("MusicVolume = 0.5"));
    }
}

TEST_CASE("Wrong values in the file of the player do not count, and the game starts with its own")
{
    const MPlayerFolderTest Player;
    Player.Write("[audio]\nMusicVolume = \"loud\"\nUIVolume = 0.5\n[p]\nFixedStepRate = 0\n[gone]\nSetting = 1\n");
    MSettings Settings;
    Player.Start(Settings);
    CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 1.0f);
    CHECK(Settings.GetSettings<FAudioSettings>().UIVolume == 0.5f);
    CHECK(Settings.GetSettings<FTimeSettings>().FixedStepRate == 60.0f);
}

TEST_CASE("A cheat in the file of the player does nothing in a Shipping build")
{
    const MPlayerFolderTest Player;
    Player.Write("[p]\nTimeScale = 0.5\n");
    MSettings Settings;
    Player.Start(Settings);
#if ENGINE_BUILD_SHIPPING
    CHECK(Settings.GetSettings<FTimeSettings>().TimeScale == 1.0f);
    CHECK(Settings.SetAndSave("p.TimeScale", "2", ESettingLayer::User).IsError());
    CHECK(Settings.GetSettings<FTimeSettings>().TimeScale == 1.0f);
#else
    CHECK(Settings.GetSettings<FTimeSettings>().TimeScale == 0.5f);
#endif
}

TEST_CASE("Without a folder that takes files, an option holds until the game closes and the error says why")
{
    const MPlayerFolderTest Player;

    // A folder in the place of the file cannot be written over
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Player.Desc.PlayerSettingsFile, "Folder")).IsOk());
    MSettings Settings;
    Player.Start(Settings);
    const TResult<void> Saved = Settings.SetAndSave("audio.MusicVolume", "0.5", ESettingLayer::User);
    REQUIRE(Saved.IsError());
    CHECK(Saved.GetError().Message.Contains("Settings.ini"));
    CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 0.5f);
}
