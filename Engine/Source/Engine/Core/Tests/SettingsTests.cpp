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

TEST_CASE("Values are checked against the type and the options of their setting")
{
    MSettingRegistry Settings;
    FSettingDesc StepsDesc;
    StepsDesc.Name = "p.MaxStepsPerFrame";
    const TSetting<int32> Steps = Settings.Register<int32>(StepsDesc, 5);
    FSettingDesc ScaleDesc;
    ScaleDesc.Name = "ui.Scale";
    const TSetting<float> Scale = Settings.Register<float>(ScaleDesc, 1.0f);
    FSettingDesc QualityDesc;
    QualityDesc.Name = "r.Quality";
    QualityDesc.Options = {"Low", "High"};
    const TSetting<FString> Quality = Settings.Register<FString>(QualityDesc, FString("Low"));

    CHECK(Settings.SetValue("p.MaxStepsPerFrame", "8", ESettingLayer::Console).IsOk());
    CHECK(Steps.Get() == 8);
    CHECK(Settings.SetValue("p.MaxStepsPerFrame", "8.5", ESettingLayer::Console).IsError());
    CHECK(Settings.SetValue("ui.Scale", "1.25", ESettingLayer::Console).IsOk());
    CHECK(Scale.Get() == doctest::Approx(1.25f));
    CHECK(Settings.SetValue("ui.Scale", "big", ESettingLayer::Console).IsError());

    CHECK(Settings.SetValue("r.Quality", "high", ESettingLayer::Console).IsOk());
    CHECK(Quality.Get() == "High");
    const TResult<void> Wrong = Settings.SetValue("r.Quality", "Medium", ESettingLayer::Console);
    REQUIRE(Wrong.IsError());
    CHECK(Wrong.GetError().Message.Contains("Low, High"));
    CHECK(Settings.SetValue("ui.Missing", "1", ESettingLayer::Console).IsError());
}

TEST_CASE("A read-only setting keeps the value it had when it was registered")
{
    MSettingRegistry Settings;
    const char* Arguments[] = {"Game", "-p.FixedStepRate=120", "-ExitAfterFrames=5"};
    FCommandLine CommandLine = FCommandLine::Parse(3, Arguments);
    Settings.LoadCommandLine(CommandLine);
    FSettingDesc RateDesc;
    RateDesc.Name = "p.FixedStepRate";
    RateDesc.bReadOnly = true;
    const TSetting<int32> Rate = Settings.Register<int32>(RateDesc, 60);
    CHECK(Rate.Get() == 120);
    CHECK(Settings.FindSetting("p.FixedStepRate")->Source == ESettingLayer::CommandLine);

    const TResult<void> Changed = Settings.SetValue("p.FixedStepRate", "30", ESettingLayer::Console);
    REQUIRE(Changed.IsError());
    CHECK(Changed.GetError().Message.Contains("read at start"));
    Settings.LoadCommandLine(FCommandLine());
    CHECK(Rate.Get() == 120);
}

TEST_CASE("OnChanged runs when the value changes, not when it is registered or set to the same value")
{
    MSettingRegistry Settings;
    int32 Changes = 0;
    FSettingDesc GodModeDesc;
    GodModeDesc.Name = "game.GodMode";
    GodModeDesc.bCheat = true;
    GodModeDesc.OnChanged = [&Changes]()
    {
        ++Changes;
    };
    const TSetting<bool> GodMode = Settings.Register<bool>(GodModeDesc, false);
    CHECK(Changes == 0);
#if ENGINE_BUILD_SHIPPING
    // Shipping builds refuse cheats and keep their default
    CHECK(Settings.SetValue("game.GodMode", "true", ESettingLayer::Console).IsError());
    CHECK_FALSE(GodMode.Get());
    CHECK(Changes == 0);
#else
    REQUIRE(Settings.SetValue("game.GodMode", "true", ESettingLayer::Console).IsOk());
    REQUIRE(Settings.SetValue("game.GodMode", "yes", ESettingLayer::Console).IsOk());
    CHECK(GodMode.Get());
    CHECK(Changes == 1);
#endif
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

TEST_CASE("A broken settings file is refused with its line, and a missing one is an empty layer")
{
    const MTemporaryDirectory Directory;
    const FString Broken = LPathLibrary::Combine(Directory.GetPath(), "Broken.ini");
    REQUIRE(LFileSystemLibrary::WriteTextFile(Broken, "[r]\nVSync = \n").IsOk());

    MSettingRegistry Settings;
    const TResult<void> Loaded = Settings.LoadFile(ESettingLayer::Project, Broken);
    REQUIRE(Loaded.IsError());
    CHECK(Loaded.GetError().Message.Contains("Broken.ini:2"));

    CHECK(Settings.LoadFile(ESettingLayer::Platform, LPathLibrary::Combine(Directory.GetPath(), "Missing.ini")).IsOk());
    CHECK_FALSE(Settings.HasValues(ESettingLayer::Platform));
    CHECK(Settings.GetFile(ESettingLayer::Platform).EndsWith("Missing.ini"));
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

TEST_CASE("A settings file that others broke is not overwritten, and takes changes again once it is corrected")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "Project.ini");
    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "ui.Scale";
    const TSetting<float> Scale = Settings.Register<float>(Desc, 1.0f);
    Desc.Name = "audio.Volume";
    (void)Settings.Register<float>(Desc, 1.0f);
    REQUIRE(Settings.LoadFile(ESettingLayer::Project, File).IsOk());
    REQUIRE(Settings.SetAndSave("ui.Scale", "2", ESettingLayer::Project).IsOk());

    const FString Broken = "[ui]\nScale = \n[audio]\nVolume = 0.5\n";
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, Broken).IsOk());
    for (int32 Try = 0; Try < 2; ++Try)
    {
        const TResult<void> Set = Settings.SetAndSave("audio.Volume", "0.75", ESettingLayer::Project);
        REQUIRE(Set.IsError());
        CHECK(Set.GetError().Message.Contains("Project.ini:2"));
        CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue() == Broken);
        CHECK(Scale.Get() == 2.0f);
    }

    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "[ui]\nScale = 3.0\n").IsOk());
    REQUIRE(Settings.SetAndSave("audio.Volume", "0.75", ESettingLayer::Project).IsOk());
    CHECK(Scale.Get() == 3.0f);
    CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue().Contains("[ui]\nScale = 3.0\n"));
}

TEST_CASE("A settings file goes away with its last value")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "Project.ini");
    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "audio.Volume";
    (void)Settings.Register<float>(Desc, 1.0f);
    REQUIRE(Settings.LoadFile(ESettingLayer::Project, File).IsOk());
    REQUIRE(Settings.SetValue("audio.Volume", "0.5", ESettingLayer::Project).IsOk());
    REQUIRE(Settings.SaveFile(ESettingLayer::Project).IsOk());
    CHECK(LFileSystemLibrary::Exists(File));
    Settings.ResetValue("audio.Volume", ESettingLayer::Project);
    CHECK(Settings.SaveFile(ESettingLayer::Project).IsOk());
    CHECK_FALSE(LFileSystemLibrary::Exists(File));
    CHECK(Settings.SaveFile(ESettingLayer::Project).IsOk());
}

TEST_CASE("Setting and saving a value writes its layer's file, and a run without that file keeps the value")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "User.ini");
    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "ui.Scale";
    const TSetting<float> Scale = Settings.Register<float>(Desc, 1.0f);
    CHECK(Settings.SetAndSave("ui.Scale", "1.5", ESettingLayer::User).IsOk());
    CHECK(Scale.Get() == 1.5f);
    CHECK(Settings.ResetAndSave("ui.Scale", ESettingLayer::User).IsOk());
    CHECK(Scale.Get() == 1.0f);

    REQUIRE(Settings.LoadFile(ESettingLayer::User, File).IsOk());
    REQUIRE(Settings.SetAndSave("ui.Scale", "2", ESettingLayer::User).IsOk());
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(File);
    REQUIRE(Text.IsOk());
    CHECK(Text->Contains("[ui]\nScale = 2.0\n"));

    // A value that is refused changes nothing
    CHECK(Settings.SetAndSave("ui.Scale", "big", ESettingLayer::User).IsError());
    CHECK(Scale.Get() == 2.0f);
    REQUIRE(Settings.ResetAndSave("ui.Scale", ESettingLayer::User).IsOk());
    CHECK_FALSE(LFileSystemLibrary::Exists(File));

    // A file that cannot be written is an error: here a folder has its name
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::Combine(File, "Folder")).IsOk());
    CHECK(Settings.SetAndSave("ui.Scale", "3", ESettingLayer::User).IsError());
}

TEST_CASE("A setting's info tells what each layer holds")
{
    MSettingRegistry Settings;
    FSettingDesc Desc;
    Desc.Name = "p.MaxStepsPerFrame";
    (void)Settings.Register<int32>(Desc, 5);
    REQUIRE(Settings.SetValue("p.MaxStepsPerFrame", "3", ESettingLayer::Project).IsOk());
    REQUIRE(Settings.SetValue("p.MaxStepsPerFrame", "8", ESettingLayer::User).IsOk());
    const TOptional<FSettingInfo> Info = Settings.FindSetting("p.MaxStepsPerFrame");
    REQUIRE(Info.IsSet());
    REQUIRE(Info->LayerValues.Num() == 6);
    CHECK(Info->LayerValues[0].GetValue() == "5");
    CHECK(Info->LayerValues[static_cast<int32>(ESettingLayer::Project)].GetValue() == "3");
    CHECK_FALSE(Info->LayerValues[static_cast<int32>(ESettingLayer::Platform)].IsSet());
    CHECK(Info->LayerValues[static_cast<int32>(ESettingLayer::User)].GetValue() == "8");
    CHECK(Info->Source == ESettingLayer::User);
}

TEST_CASE("A settings struct listener may add and remove listeners while it runs")
{
    MSettingRegistry Settings;
    Settings.Register<FTestSoundSettings>();
    TArray<FString> Calls;
    const int32 First = 0;
    const int32 Second = 0;
    const int32 Added = 0;
    Settings.AddOnStructChanged(&First, [&](const FStructInfo&)
    {
        Calls.Add("First");
        Settings.RemoveOnStructChanged(&Second);
        Settings.AddOnStructChanged(&Added, [&Calls](const FStructInfo&)
        {
            Calls.Add("Added");
        });
    });
    Settings.AddOnStructChanged(&Second, [&Calls](const FStructInfo&)
    {
        Calls.Add("Second");
    });

    REQUIRE(Settings.SetValue("audio.Volume", "0.5", ESettingLayer::Console).IsOk());
    CHECK(Calls == TArray<FString>{"First"});

    Settings.RemoveOnStructChanged(&First);
    Calls.Clear();
    REQUIRE(Settings.SetValue("audio.Volume", "0.6", ESettingLayer::Console).IsOk());
    CHECK(Calls == TArray<FString>{"Added"});
}

TEST_CASE("A settings struct registers a setting for each member marked Setting and keeps the struct up to date")
{
    MSettingRegistry Settings;
    TArray<FString> Changed;
    const int32 Owner = 0;
    Settings.AddOnStructChanged(&Owner, [&Changed](const FStructInfo& Struct)
    {
        Changed.Add(Struct.Name);
    });
    const FTestSoundSettings& Sound = Settings.Register<FTestSoundSettings>();
    CHECK(&Settings.GetSettings<FTestSoundSettings>() == &Sound);
    CHECK(Changed.IsEmpty());

    const TOptional<FSettingInfo> Volume = Settings.FindSetting("audio.Volume");
    REQUIRE(Volume.IsSet());
    CHECK(Volume->Description == "How loud every sound plays");
    CHECK(Volume->Section == "Audio");
    CHECK(Volume->Type == ESettingType::Float);
    CHECK(Settings.FindSetting("audio.MaxVoices")->bReadOnly);
    CHECK(Settings.FindSetting("audio.Device")->bCheat);
    CHECK(Settings.FindSetting("audio.Quality")->Options == TArray<FString>{"Low", "High"});
    CHECK(Settings.FindSetting("audio.Quality")->Value == "High");
    CHECK_FALSE(Settings.FindSetting("audio.Hidden").IsSet());
    CHECK_FALSE(Settings.FindSetting("audio.bEnabled").IsSet());

    REQUIRE(Settings.SetValue("audio.Volume", "0.3", ESettingLayer::Console).IsOk());
    CHECK(Sound.Volume == 0.3f);
    CHECK(Changed == TArray<FString>{"FTestSoundSettings"});
    REQUIRE(Settings.SetValue("audio.Enabled", "false", ESettingLayer::Console).IsOk());
    REQUIRE(Settings.SetValue("audio.Quality", "low", ESettingLayer::Console).IsOk());
    CHECK_FALSE(Sound.bEnabled);
    CHECK(Sound.Quality == ETestQuality::Low);
    CHECK(Settings.SetValue("audio.MaxVoices", "8", ESettingLayer::Console).IsError());
    CHECK(Sound.MaxVoices == 32);

    // A value the layers had before the struct registered is its first value
    MSettingRegistry Loaded;
    const char* Arguments[] = {"Game", "-audio.Volume=0.25"};
    Loaded.LoadCommandLine(FCommandLine::Parse(2, Arguments));
    CHECK(Loaded.Register<FTestSoundSettings>().Volume == 0.25f);

    Settings.RemoveOnStructChanged(&Owner);
    Changed.Clear();
    Settings.ResetValue("audio.Volume", ESettingLayer::Console);
    CHECK(Sound.Volume == 1.0f);
    CHECK(Changed.IsEmpty());
}

TEST_CASE("A number outside the ClampMin and ClampMax of its member is not a value of the setting")
{
    MSettingRegistry Settings;
    const char* Arguments[] = {"Game", "-audio.Volume=1.5", "-audio.MaxVoices=0"};
    Settings.LoadCommandLine(FCommandLine::Parse(3, Arguments));
    const FTestSoundSettings& Sound = Settings.Register<FTestSoundSettings>();
    CHECK(Sound.Volume == 1.0f);
    CHECK(Sound.MaxVoices == 32);

    const TResult<void> Loud = Settings.SetValue("audio.Volume", "2", ESettingLayer::Console);
    REQUIRE(Loud.IsError());
    CHECK(Loud.GetError().Message == "audio.Volume takes a number from 0 to 1, not '2'.");
    CHECK(Settings.CheckValue("audio.MaxVoices", "0").GetError().Message == "audio.MaxVoices takes a whole number of at least 1, not '0'.");
    CHECK(Settings.SetValue("audio.Volume", "0", ESettingLayer::Console).IsOk());
    CHECK(Sound.Volume == 0.0f);
}

TEST_CASE("A member of a settings struct marked Preference is a person's own choice, and the others are the project's")
{
    MSettingRegistry Settings;
    Settings.Register<FTestSoundSettings>();
    Settings.Register<FTestLookSettings>();
    CHECK(Settings.FindSetting("look.ListWidth")->bPreference);
    CHECK_FALSE(Settings.FindSetting("audio.Volume")->bPreference);
}

TEST_CASE("An area whose settings stand on both sides of another area is one table, so its file can be read again")
{
    const MTemporaryDirectory Directory;
    const FString File = LPathLibrary::Combine(Directory.GetPath(), "User.ini");
    static constexpr FStringView Names[] = {"look.Bold", "look.Colors.Back", "look.Dark"};
    const auto Open = [&File](MSettingRegistry& Settings)
    {
        for (const FStringView Name : Names)
        {
            FSettingDesc Desc;
            Desc.Name = FString(Name);
            (void)Settings.Register<int32>(MoveTemp(Desc), 1);
        }
        return Settings.LoadFile(ESettingLayer::User, File).IsOk();
    };
    MSettingRegistry Settings;
    REQUIRE(Open(Settings));
    for (const FStringView Name : Names)
    {
        REQUIRE(Settings.SetAndSave(Name, "7", ESettingLayer::User).IsOk());
    }

    MSettingRegistry Again;
    CHECK(Open(Again));
    for (const FStringView Name : Names)
    {
        CHECK(Again.FindSetting(Name)->Value == "7");
    }
}
