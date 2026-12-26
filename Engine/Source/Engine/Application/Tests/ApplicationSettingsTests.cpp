#include "Application/Libraries/LApplicationSettingsLibrary.h"
#include "Application/Types/FApplicationDesc.h"
#include "Application/Types/FTimeSettings.h"
#include "Audio/Types/FAudioSettings.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

#include <doctest/doctest.h>

// A released game with a folder of its player, deleted at the end
class MPlayerFolderTest final
{
public: // Functions
    /** Makes the folder */
    MPlayerFolderTest()
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
        Desc.PlayerSettingsFile = LPathLibrary::Combine(Directory, "Settings.ini");
    }

    ~MPlayerFolderTest()
    {
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
    }

    MPlayerFolderTest(const MPlayerFolderTest&) = delete;
    MPlayerFolderTest& operator=(const MPlayerFolderTest&) = delete;

    /** Writes Text into the player's file */
    void Write(FStringView Text) const { REQUIRE(LFileSystemLibrary::WriteTextFile(Desc.PlayerSettingsFile, Text).IsOk()); }

    /** Starts the game: loads its files into Settings, then registers what the engine has */
    void Start(MSettingRegistry& Settings) const
    {
        LApplicationSettingsLibrary::LoadFiles(Settings, Desc);
        Settings.Register<FAudioSettings>();
        Settings.Register<FTimeSettings>();
    }

    /** The file that a damaged one becomes */
    [[nodiscard]] FString GetAsideFile() const { return LPathLibrary::Combine(Directory, "Settings.damaged.ini"); }

public: // Variables
    /** The folder of the player */
    FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("PlayerFolderTest-{}", FGuid::NewGuid()));

    /** The game */
    FApplicationDesc Desc;
};

TEST_CASE("An option that a released game saves is there at the next start")
{
    const MPlayerFolderTest Player;
    {
        MSettingRegistry Settings;
        Player.Start(Settings);
        CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 1.0f);
        REQUIRE(Settings.SetAndSave("audio.MusicVolume", "0.5", ESettingLayer::User).IsOk());
    }
    MSettingRegistry Settings;
    Player.Start(Settings);
    CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 0.5f);
    CHECK(Settings.GetFile(ESettingLayer::User) == Player.Desc.PlayerSettingsFile);
}

TEST_CASE("A damaged file of the player goes aside, and the game saves new options")
{
    const MPlayerFolderTest Player;
    for (const FStringView Damaged : {"[audio]\nMusicVolume = ", "\x01\xFF\x02 not a settings file"})
    {
        Player.Write(Damaged);
        MSettingRegistry Settings;
        Player.Start(Settings);
        CHECK(Settings.GetSettings<FAudioSettings>().MusicVolume == 1.0f);
        CHECK(LFileSystemLibrary::ReadTextFile(Player.GetAsideFile()).GetValue() == Damaged);
        CHECK_FALSE(LFileSystemLibrary::Exists(Player.Desc.PlayerSettingsFile));

        REQUIRE(Settings.SetAndSave("audio.MusicVolume", "0.5", ESettingLayer::User).IsOk());
        CHECK(LFileSystemLibrary::ReadTextFile(Player.Desc.PlayerSettingsFile).GetValue().Contains("MusicVolume = 0.5"));
    }
}
