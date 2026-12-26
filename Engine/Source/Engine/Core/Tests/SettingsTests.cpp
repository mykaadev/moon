#include "Core/Settings/Registries/MSettingRegistry.h"

#include "SettingsTestTypes.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>

TEST_CASE("A setting takes the value of its highest layer, and goes back down when that value is reset")
{
    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "r.VSync";
    Desc.Description = "Wait for the display";
    const TSetting<bool> VSync = Settings.Register<bool>(Desc, true);
    CHECK(VSync.Get());
    CHECK(Settings.FindSetting("r.VSync")->Source == ESettingLayer::Default);

    REQUIRE(Settings.SetValue("r.VSync", "off", ESettingLayer::User).IsOk());
    CHECK_FALSE(VSync.Get());
    CHECK(Settings.FindSetting("r.VSync")->Source == ESettingLayer::User);

    REQUIRE(Settings.SetValue("R.VSYNC", "1", ESettingLayer::Console).IsOk());
    CHECK(VSync.Get());
    CHECK(Settings.FindSetting("r.vsync")->Source == ESettingLayer::Console);

    Settings.ResetValue("r.VSync", ESettingLayer::Console);
    CHECK_FALSE(VSync.Get());
    Settings.MoveValues(ESettingLayer::User, ESettingLayer::Console);
    CHECK_FALSE(Settings.HasValues(ESettingLayer::User));
    CHECK(Settings.FindSetting("r.VSync")->Source == ESettingLayer::Console);
}

TEST_CASE("A settings file keeps its values through a save and a load, including values no code has registered")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "User.ini");
    {
        MSettingRegistry Settings;
        REQUIRE(Settings.LoadFile(ESettingLayer::User, File).IsOk());
        FSettingDesc Desc;
        Desc.Name = "r.VSync";
        (void)Settings.Register<bool>(Desc, true);
        Desc.Name = "ui.Scale";
        (void)Settings.Register<float>(Desc, 1.0f);
        Desc.Name = "Playground.Cheats.Seed";
        (void)Settings.Register<FString>(Desc, FString("x"));
        REQUIRE(Settings.SetValue("r.VSync", "false", ESettingLayer::User).IsOk());
        REQUIRE(Settings.SetValue("ui.Scale", "2", ESettingLayer::User).IsOk());
        REQUIRE(Settings.SetValue("Playground.Cheats.Seed", "a \"quoted\" seed", ESettingLayer::User).IsOk());
        REQUIRE(Settings.SaveFile(ESettingLayer::User).IsOk());
    }

    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(File);
    REQUIRE(Text.IsOk());
    CHECK(Text->Contains("[r]\nVSync = false\n"));
    CHECK(Text->Contains("[ui]\nScale = 2.0\n"));
    CHECK(Text->Contains("[Playground.Cheats]\nSeed = \"a \\\"quoted\\\" seed\"\n"));

    // Values load before their settings register, and survive a save while unregistered
    MSettingRegistry Settings;
    REQUIRE(Settings.LoadFile(ESettingLayer::User, File).IsOk());
    REQUIRE(Settings.SaveFile(ESettingLayer::User).IsOk());
    REQUIRE(Settings.LoadFile(ESettingLayer::User, File).IsOk());
    FSettingDesc Desc;
    Desc.Name = "r.VSync";
    const TSetting<bool> VSync = Settings.Register<bool>(Desc, true);
    Desc.Name = "ui.Scale";
    const TSetting<float> Scale = Settings.Register<float>(Desc, 1.0f);
    Desc.Name = "Playground.Cheats.Seed";
    const TSetting<FString> Seed = Settings.Register<FString>(Desc, FString("x"));
    CHECK_FALSE(VSync.Get());
    CHECK(Scale.Get() == doctest::Approx(2.0f));
    CHECK(Seed.Get() == "a \"quoted\" seed");
}

TEST_CASE("A settings file that could not be read is neither overwritten nor deleted")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "Project.ini");
    const FString Broken = "[ui]\nScale = 2.0\n[r]\nVSync = \n";
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, Broken).IsOk());

    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "audio.Volume";
    (void)Settings.Register<float>(Desc, 1.0f);
    REQUIRE(Settings.LoadFile(ESettingLayer::Project, File).IsError());

    // The error names the file, so a person knows what to correct
    const TResult<void> Set = Settings.SetAndSave("audio.Volume", "0.5", ESettingLayer::Project);
    REQUIRE(Set.IsError());
    CHECK(Set.GetError().Message.Contains("Project.ini:4"));
    CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue() == Broken);

    // A layer without values removes its file, but not this one
    CHECK(Settings.ResetAndSave("audio.Volume", ESettingLayer::Project).IsError());
    REQUIRE(LFileSystemLibrary::Exists(File));
    CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue() == Broken);

    // Corrected and read again, the file takes changes and keeps its other values
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[ui]\nScale = 2.0\n[r]\nVSync = false\n").IsOk());
    REQUIRE(Settings.LoadFile(ESettingLayer::Project, File).IsOk());
    REQUIRE(Settings.SetAndSave("audio.Volume", "0.5", ESettingLayer::Project).IsOk());
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(File);
    REQUIRE(Text.IsOk());
    CHECK(Text->Contains("[audio]\nVolume = 0.5\n"));
    CHECK(Text->Contains("[ui]\nScale = "));
    CHECK(Text->Contains("[r]\nVSync = "));
}

TEST_CASE("A save keeps what others changed in the settings file since it was read")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "Project.ini");
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[ui]\nScale = 2.0\n").IsOk());
    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "ui.Scale";
    const TSetting<float> Scale = Settings.Register<float>(Desc, 1.0f);
    int32 Changes = 0;
    Desc.Name = "audio.Volume";
    Desc.OnChanged = [&Changes]()
    {
        ++Changes;
    };
    const TSetting<float> Volume = Settings.Register<float>(Desc, 1.0f);
    Desc.OnChanged = TFunction<void()>();
    Desc.Name = "r.VSync";
    (void)Settings.Register<bool>(Desc, true);
    REQUIRE(Settings.LoadFile(ESettingLayer::Project, File).IsOk());

    // Others change one value and add another
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[ui]\nScale = 3.0\n[audio]\nVolume = 0.5\n").IsOk());
    REQUIRE(Settings.SetAndSave("r.VSync", "false", ESettingLayer::Project).IsOk());
    CHECK(Scale.Get() == 3.0f);
    CHECK(Volume.Get() == 0.5f);
    CHECK(Changes == 1);
    FString Text = LFileSystemLibrary::ReadTextFile(File).GetValue();
    CHECK(Text.Contains("[ui]\nScale = 3.0\n"));
    CHECK(Text.Contains("[audio]\nVolume = 0.5\n"));
    CHECK(Text.Contains("[r]\nVSync = false\n"));

    // The same values read again are no change
    REQUIRE(Settings.LoadFile(ESettingLayer::Project, File).IsOk());
    CHECK(Changes == 1);

    // The last value goes, but not the file, as it has a new one
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[r]\nVSync = false\n").IsOk());
    REQUIRE(Settings.ResetAndSave("audio.Volume", ESettingLayer::Project).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[r]\nVSync = false\n[game]\nSeed = 7\n").IsOk());
    REQUIRE(Settings.ResetAndSave("r.VSync", ESettingLayer::Project).IsOk());
    REQUIRE(LFileSystemLibrary::Exists(File));
    CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue().Contains("[game]\nSeed = "));

    // Values that move into a layer join those of its file
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[game]\nSeed = 8\n").IsOk());
    REQUIRE(Settings.SetValue("audio.Volume", "0.25", ESettingLayer::Console).IsOk());
    Settings.MoveValues(ESettingLayer::Console, ESettingLayer::Project);
    REQUIRE(Settings.SaveFile(ESettingLayer::Project).IsOk());
    Text = LFileSystemLibrary::ReadTextFile(File).GetValue();
    CHECK(Text.Contains("[audio]\nVolume = 0.25\n"));
    CHECK(Text.Contains("[game]\nSeed = \"8\"\n"));

    // A file that others removed holds only the new value
    REQUIRE(LFileSystemLibrary::DeleteFile(File).IsOk());
    REQUIRE(Settings.SetAndSave("ui.Scale", "2", ESettingLayer::Project).IsOk());
    CHECK_FALSE(LFileSystemLibrary::ReadTextFile(File).GetValue().Contains("Volume"));
}
