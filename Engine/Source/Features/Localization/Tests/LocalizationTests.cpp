#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Logging/Interfaces/ILogListener.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"
#include "Localization/Libraries/LTestLanguageLibrary.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"
#include "Platform/Libraries/LPlatformLocaleLibrary.h"
#include "World/Objects/MSession.h"

#include <doctest/doctest.h>

static constexpr FStringView French = "# Translated by two people\n"
                                      "[Language]\nCode = \"fr\"\nName = \"Français\"\n\n"
                                      "[Texts.\"Hud.CoinsFound\"]\nSource = \"{Count} {Count|one:coin|other:coins}\"\n"
                                      "Text = \"{Count} {Count|one:pièce|other:pièces}\"\n\n"
                                      "[Texts.\"Hud.Took\"]\nSource = \"You took {Item}\"\nText = \"{Item} : dans le sac\"\n\n"
                                      "[Texts.\"Hud.Untold\"]\nSource = \"Nobody knows\"\n";

// The problems that the log tells while it lives
class MLoggedProblems final : public ILogListener
{
public: // Functions
    /** Constructor */
    MLoggedProblems() { LLogLibrary::AddListener(*this); }

    ~MLoggedProblems() override { LLogLibrary::RemoveListener(*this); }

    MLoggedProblems(const MLoggedProblems&) = delete;
    MLoggedProblems& operator=(const MLoggedProblems&) = delete;

    //~ Begin ILogListener
    void OnLogLine(const FLogLine& Line) override
    {
        if (Line.Category == "Localization" && (Line.Level == ELogLevel::Warning || Line.Level == ELogLevel::Error))
        {
            Lines.Add(Line.Message);
        }
    }
    //~ End ILogListener

public: // Variables
    /** The problems, in order */
    TArray<FString> Lines;
};

// A game with language files, and a player who picks one of them
class MLocalizationTest final
{
public: // Functions
    /** Constructor. The texts are in English, and the player has not changed the language */
    MLocalizationTest()
        : Directory(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonLocalizationTest-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
        FLocalizationAssetTypes::Register(AssetTypes);
        (void)Settings.Register<FTextSettings>();
    }

    ~MLocalizationTest()
    {
        Session.Stop();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
    }

    MLocalizationTest(const MLocalizationTest&) = delete;
    MLocalizationTest& operator=(const MLocalizationTest&) = delete;

    /** Writes the language file Name, which keeps its id when it was there */
    void WriteFile(FStringView Name, FStringView Text)
    {
        FAssetMeta Meta;
        Meta.Id = Ids.FindOrAdd(FString(Name));
        if (!Meta.Id.IsValid())
        {
            Meta.Id = FAssetId::New();
            Ids.Add(FString(Name), Meta.Id);
        }
        Meta.Type = "Language";
        REQUIRE(LAssetFileLibrary::Save(GetPath(Name), Meta, Text).IsOk());
    }

    /** The path of the language file Name */
    [[nodiscard]] FString GetPath(FStringView Name) const { return LAssetFileLibrary::GetPath(Directory, Name); }

    /** Starts the game with Language in text.Language */
    SLocalizationSubsystem& Start(FStringView Language)
    {
        SetLanguage(Language);
        Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
        Registry->WatchFiles();
        Session.Seed(*Registry);
        Session.Seed(Settings);
        SLocalizationSubsystem& Localization = Session.AddSubsystem<SLocalizationSubsystem>(EFramePhase::BeforeRender);
        Session.Start();
        return Localization;
    }

    /** Gives the player a file for options, which automated runs do not have; before Start */
    void AddPlayerFile() { REQUIRE(Settings.LoadFile(ESettingLayer::User, LPathLibrary::Combine(Directory, "Settings.ini")).IsOk()); }

    /** Changes text.SourceLanguage */
    void SetSourceLanguage(FStringView Language) { REQUIRE(Settings.SetValue("text.SourceLanguage", Language, ESettingLayer::Console).IsOk()); }

    /** Changes text.Language, as an options menu does */
    void SetLanguage(FStringView Language) { REQUIRE(Settings.SetValue("text.Language", Language, ESettingLayer::Console).IsOk()); }

    /** What text.Language says */
    [[nodiscard]] const FString& GetLanguageSetting() const { return Settings.GetSettings<FTextSettings>().Language; }

    /** Runs the frame that finds the files that were written or deleted */
    void RunFrameAfterChange()
    {
        REQUIRE(Registry->Rescan().IsOk());
        Registry->PollChanges();
        for (int32 Try = 0; Try < 500 && Registry->GetChangedAssets().IsEmpty(); ++Try)
        {
            LSystemLibrary::Sleep(0.01);
            Registry->PollChanges();
        }
        Session.RunPhase(EFramePhase::BeforeRender, 0.016f);
    }

    /** Runs a frame in which no file changed */
    void RunQuietFrame()
    {
        Registry->PollChanges();
        Session.RunPhase(EFramePhase::BeforeRender, 0.016f);
    }

private: // Variables
    /** The content folder */
    FString Directory;

    /** The id of each written file, by its name */
    TMap<FString, FAssetId> Ids;

    /** The types of the assets */
    MAssetTypeRegistry AssetTypes;

    /** The assets, once the game started */
    TUniquePtr<MAssetRegistry> Registry;

    /** The settings of the player */
    MSettingRegistry Settings;

    /** What the localization runs in; the last member, so that it goes first */
    MSession Session;
};

/** The text of a HUD that counts Count coins */
static FText MakeCoins(int32 Count)
{
    return MTEXT("Hud.CoinsFound", "{Count} {Count|one:coin|other:coins}").With("Count", Count);
}

TEST_CASE("A language file is written as it was read")
{
    const FStringView Text = "# Two people\n\n[Language]\nCode = \"fr\"\nName = \"Français\"\n\n"
                             "[Texts.\"Hud.A\"]\nSource = \"A\\nB\"\nText = \"À\\nB\"\nPlace = \"Hud: Title\"\nNote = \"Two lines\"\n\n"
                             "[Texts.\"Items.Names#0011223344556677\"]\nSource = \"Rope\"\nText = \"Corde\"\n";
    TResult<FLanguage> Language = LLanguageFileLibrary::Parse(Text, "French");
    REQUIRE(Language.IsOk());
    CHECK(Language->Code == "fr");
    REQUIRE(Language->Texts.Num() == 2);
    CHECK(Language->Texts[0].Source == "A\nB");
    CHECK(Language->Texts[1].Id == "Items.Names#0011223344556677");
    CHECK(LLanguageFileLibrary::Write(*Language, "# Two people\n") == Text);

    // The order of the texts comes from their ids
    const FLanguageText First = Language->Texts[0];
    Language->Texts.RemoveAt(0);
    Language->Texts.Add(First);
    CHECK(LLanguageFileLibrary::Write(*Language, "# Two people\n") == Text);
    CHECK(LLanguageFileLibrary::ParseHead(Text, "French")->Texts.IsEmpty());
    CHECK(LLanguageFileLibrary::ParseHead(Text, "French")->Name == "Français");
}

TEST_CASE("A damaged language file says what is wrong and where")
{
    const auto GetProblem = [](FStringView Text)
    {
        const TResult<FLanguage> Language = LLanguageFileLibrary::Parse(Text, "Languages/French");
        REQUIRE(Language.IsError());
        return Language.GetError().Message;
    };
    CHECK(GetProblem("[Language]\nCode = \"fr\"\n<<<<<<< HEAD\n").Contains("Languages/French:3"));
    CHECK(GetProblem("[Language]\nName = \"Français\"\n").Contains("no Code"));
    CHECK(GetProblem("[Texts]\n").Contains("no Code"));
    CHECK(GetProblem("[Language]\nCode = \"fr\"\n[Texts]\n\"Hud.A\" = \"A\"\n").Contains("the text 'Hud.A' must be a table"));
    CHECK(GetProblem("[Language]\nCode = \"fr\"\n[Texts.\"Hud.A\"]\nText = 5\n").Contains("the text 'Hud.A'"));

    // Words that are written wrong would be lost without a sign
    CHECK(GetProblem("[Language]\nCode = \"fr\"\n[Texts.\"Hud.A\"]\ntext = \"A\"\n").Contains("the text 'Hud.A' has the unknown key 'text'"));
    CHECK(GetProblem("[Language]\nCode = \"fr\"\nTeam = \"Lyon\"\n").Contains("[Language] has the unknown key 'Team'"));
    CHECK(GetProblem("[Language]\nCode = \"fr\"\n[Text.\"Hud.A\"]\nText = \"A\"\n").Contains("has the unknown key 'Text'"));
    CHECK(GetProblem("[Language]\nCode = \"fr\"\n[Texts.Hud.Coins]\nText = \"A\"\n").Contains("the text 'Hud' has no category"));
}

TEST_CASE("Texts are shown in the language of the player, and in the source language without a translation")
{
    MLocalizationTest Test;
    Test.WriteFile("French", French);
    const MLoggedProblems Problems;
    SLocalizationSubsystem& Localization = Test.Start("fr");
    CHECK(Localization.GetLanguage() == "fr");
    CHECK(Localization.GetText(MakeCoins(1)) == "1 pièce");
    CHECK(Localization.GetText(MakeCoins(0)) == "0 pièce");
    CHECK(Localization.GetText(MakeCoins(5)) == "5 pièces");

    // A text without a translation, and with an empty one, follows the plural rules of its own language
    CHECK(Localization.GetText(MTEXT("Hud.Untold", "Nobody knows")) == "Nobody knows");
    CHECK(Localization.GetText(MTEXT("Hud.New", "{Count|one:coin|other:coins}").With("Count", 0)) == "coins");
    CHECK(Localization.GetText(FText()).IsEmpty());
    CHECK(Problems.Lines.IsEmpty());

    const TArray<FLanguageInfo>& Languages = Localization.GetLanguages();
    REQUIRE(Languages.Num() == 2);
    CHECK(Languages[0].Code == "fr");
    CHECK(Languages[0].Name == "Français");
    CHECK(Languages[1].Code == "en");
}

TEST_CASE("A translation counts only for the source text that it was made from")
{
    MLocalizationTest Test;
    Test.WriteFile("French", French);
    const SLocalizationSubsystem& Localization = Test.Start("fr");
    CHECK(Localization.GetText(MTEXT("Hud.Took", "You took {Item}").With("Item", "Rope")) == "Rope : dans le sac");
    CHECK(Localization.GetText(MTEXT("Hud.Took", "You carry {Thing}").With("Thing", "Rope")) == "You carry Rope");
}

TEST_CASE("A choice goes by the form of a value, and the text shows the value")
{
    MLocalizationTest Test;
    Test.WriteFile("French", FString::Format("{}\n[Texts.\"Hud.Ready\"]\nText = \"{}\"\n", French, "{Name} {Name|female:est prête|other:est prêt}"));
    const SLocalizationSubsystem& Localization = Test.Start("fr");
    const FText Ready = MTEXT("Hud.Ready", "{Name} is ready");
    CHECK(Localization.GetText(Ready.With("Name", "Ana", "female")) == "Ana est prête");
    CHECK(Localization.GetText(Ready.With("Name", FText::FromSource("Ana", "Names"), "female")) == "Ana est prête");
    CHECK(Localization.GetText(Ready.With("Name", "Marc")) == "Marc est prêt");
}

TEST_CASE("A text inside another one is translated too, at any depth")
{
    MLocalizationTest Test;
    Test.WriteFile("French", FString::Format("{}\n[Texts.\"{}\"]\nSource = \"Rope\"\nText = \"une corde\"\n", French, FText::MakeId("Items.Names", "Rope")));
    const SLocalizationSubsystem& Localization = Test.Start("fr");
    const FText Took = MTEXT("Hud.Took", "You took {Item}").With("Item", FText::FromSource("Rope", "Items.Names"));
    CHECK(Localization.GetText(Took) == "une corde : dans le sac");
    CHECK(Localization.GetText(MTEXT("Hud.Told", "Ana says: {What}").With("What", Took)) == "Ana says: une corde : dans le sac");
    CHECK(Localization.GetText(MTEXT("Hud.Took", "You took {Item}")) == "{Item} : dans le sac");

    // The same words in another category are another text
    CHECK(Localization.GetText(FText::FromSource("Rope", "Doors")) == "Rope");
}

TEST_CASE("The language changes while the game runs, and the words that a screen keeps are out of date")
{
    MLocalizationTest Test;
    Test.WriteFile("French", French);
    Test.WriteFile("English", "[Language]\nCode = \"en\"\nName = \"English\"\n\n[Texts.\"Hud.Untold\"]\nSource = \"Nobody knows\"\nText = \"Never shown\"\nNote = \"A secret\"\n");
    const SLocalizationSubsystem& Localization = Test.Start("en");
    const FText Coins = MakeCoins(2);
    CHECK(Localization.GetText(Coins) == "2 coins");
    CHECK(Localization.GetLanguages()[0].Name == "English");

    // The project holds the source texts, and the file of their language only their notes
    CHECK(Localization.GetText(MTEXT("Hud.Untold", "Nobody knows")) == "Nobody knows");
    const uint64 Before = Localization.GetRevision();
    Test.SetLanguage("FR");
    CHECK(Localization.GetRevision() > Before);
    CHECK(Localization.GetLanguage() == "fr");
    CHECK(Localization.GetText(Coins) == "2 pièces");

    // A language that the game does not have shows the source texts, and says so
    const MLoggedProblems Problems;
    Test.SetLanguage("de");
    CHECK(Localization.GetText(Coins) == "2 coins");
    REQUIRE(Problems.Lines.Num() == 1);
    CHECK(Problems.Lines[0].Contains("text.Language is de"));
}

TEST_CASE("A preview goes before the language of the player, and changes no setting")
{
    MLocalizationTest Test;
    Test.WriteFile("French", French);
    SLocalizationSubsystem& Localization = Test.Start("en");
    const uint64 Before = Localization.GetRevision();
    Localization.SetPreview("fr");
    CHECK(Localization.GetRevision() > Before);
    CHECK(Localization.GetPreview() == "fr");
    CHECK(Localization.GetText(MakeCoins(2)) == "2 pièces");
    CHECK(Test.GetLanguageSetting() == "en");
    Localization.SetPreview("test");
    CHECK(Localization.GetText(MakeCoins(2)) == "[2 coins]");
    Localization.SetPreview("");
    CHECK(Localization.GetText(MakeCoins(2)) == "2 coins");

    // Its file can go while it shows
    Localization.SetPreview("fr");
    REQUIRE(LFileSystemLibrary::DeleteFile(Test.GetPath("French")).IsOk());
    Test.RunFrameAfterChange();
    CHECK(Localization.GetText(MakeCoins(2)) == "2 coins");
}

TEST_CASE("A language takes what it lacks from its parent")
{
    MLocalizationTest Test;
    Test.WriteFile("Portuguese", "[Language]\nCode = \"pt\"\nName = \"Português\"\n\n[Texts.\"Menu.Play\"]\nText = \"Jogar\"\n\n[Texts.\"Menu.Bus\"]\nText = \"Autocarro\"\n");
    Test.WriteFile("Brazilian", "[Language]\nCode = \"pt-BR\"\nName = \"Português (Brasil)\"\n\n[Texts.\"Menu.Bus\"]\nText = \"Ônibus\"\n");
    const SLocalizationSubsystem& Localization = Test.Start("pt-BR");
    CHECK(Localization.GetText(MTEXT("Menu.Bus", "Bus")) == "Ônibus");
    CHECK(Localization.GetText(MTEXT("Menu.Play", "Play")) == "Jogar");
    CHECK(Localization.GetText(MTEXT("Menu.Quit", "Quit")) == "Quit");
    Test.SetLanguage("pt-PT");
    CHECK(Localization.GetLanguage() == "pt");
    CHECK(Localization.GetText(MTEXT("Menu.Bus", "Bus")) == "Autocarro");
}

TEST_CASE("Without a chosen language, the game takes the first one of the system that it has")
{
    // A computer that tells no language shows the source texts
    const TArray<FString> Preferred = LPlatformLocaleLibrary::GetPreferredLanguages();
    const FString System = Preferred.IsEmpty() ? FString("xx") : Preferred[0];
    MLocalizationTest Test;
    Test.WriteFile("System", FString::Format("[Language]\nCode = \"{}\"\n\n[Texts.\"Menu.Play\"]\nText = \"Translated\"\n", System.Split("-")[0]));
    Test.SetSourceLanguage("xx");
    Test.AddPlayerFile();
    const SLocalizationSubsystem& Localization = Test.Start("");
    CHECK(Localization.GetText(MTEXT("Menu.Play", "Play")) == (Preferred.IsEmpty() ? "Play" : "Translated"));
}

TEST_CASE("An automated run shows the source texts on every computer, or the language that it is given")
{
    const TArray<FString> Preferred = LPlatformLocaleLibrary::GetPreferredLanguages();
    const FString System = Preferred.IsEmpty() ? FString("fr") : Preferred[0].Split("-")[0];
    MLocalizationTest Test;
    Test.WriteFile("System", FString::Format("[Language]\nCode = \"{}\"\n\n[Texts.\"Menu.Play\"]\nText = \"Translated\"\n", System));
    Test.SetSourceLanguage("xx");
    const SLocalizationSubsystem& Localization = Test.Start("");
    CHECK(Localization.GetLanguage() == "xx");
    CHECK(Localization.GetText(MTEXT("Menu.Play", "Play")) == "Play");
    Test.SetLanguage(System);
    CHECK(Localization.GetText(MTEXT("Menu.Play", "Play")) == "Translated");
}

TEST_CASE("A damaged file shows the source texts, and the game goes on when it is repaired")
{
    MLocalizationTest Test;
    Test.WriteFile("French", FString::Format("{}<<<<<<< HEAD\n", French));
    const MLoggedProblems Problems;
    const SLocalizationSubsystem& Localization = Test.Start("fr");
    CHECK(Localization.GetText(MakeCoins(2)) == "2 coins");
    REQUIRE(Problems.Lines.Num() == 1);
    CHECK(Problems.Lines[0].Contains("The texts of Français are not translated"));
    CHECK(Problems.Lines[0].Contains("Content/French:"));

    const uint64 Before = Localization.GetRevision();
    Test.WriteFile("French", French);
    Test.RunFrameAfterChange();
    const uint64 After = Localization.GetRevision();
    CHECK(After > Before);
    CHECK(Localization.GetText(MakeCoins(2)) == "2 pièces");

    // Nothing changed, so the words stay as they are
    Test.RunQuietFrame();
    CHECK(Localization.GetRevision() == After);
}

TEST_CASE("A new language and one that is gone change the list while the game runs")
{
    MLocalizationTest Test;
    const SLocalizationSubsystem& Localization = Test.Start("en");
    REQUIRE(Localization.GetLanguages().Num() == 1);
    Test.WriteFile("French", French);
    Test.RunFrameAfterChange();
    REQUIRE(Localization.GetLanguages().Num() == 2);
    Test.SetLanguage("fr");
    CHECK(Localization.GetText(MakeCoins(2)) == "2 pièces");
    REQUIRE(LFileSystemLibrary::DeleteFile(Test.GetPath("French")).IsOk());
    Test.RunFrameAfterChange();
    CHECK(Localization.GetLanguages().Num() == 1);
    CHECK(Localization.GetText(MakeCoins(2)) == "2 coins");
}

TEST_CASE("Of two files of one language the first counts, and the log names both")
{
    MLocalizationTest Test;
    Test.WriteFile("French", French);
    Test.WriteFile("Old", "[Language]\nCode = \"fr\"\nName = \"Vieux\"\n");
    const MLoggedProblems Problems;
    const SLocalizationSubsystem& Localization = Test.Start("fr");
    CHECK(Localization.GetLanguages().Num() == 2);
    CHECK(Localization.GetText(MakeCoins(2)) == "2 pièces");
    REQUIRE(Problems.Lines.Num() == 1);
    CHECK(Problems.Lines[0].Contains("Content/French and Content/Old"));
}

TEST_CASE("The test language changes the words and leaves the braces")
{
    CHECK(LTestLanguageLibrary::Translate("Open") == "[Öpéñ åé]");
    CHECK(LTestLanguageLibrary::Translate("{Count} {Count|one:coin|other:coins}") == "[{Count} {Count|one:coin|other:coins}]");
    CHECK(LTestLanguageLibrary::Translate("{Time}") == "[{Time}]");
    CHECK(LTestLanguageLibrary::Translate("").IsEmpty());
    const FString Long = LTestLanguageLibrary::Translate("Shows every reef around {Name}");
    CHECK(Long.StartsWith("[Shöws évérý rééf åröûñd {Name}"));
    CHECK(LTextFormatLibrary::FindMistakes(Long).IsEmpty());

    // It needs no file, and its numbers follow the source language
    MLocalizationTest Test;
    const SLocalizationSubsystem& Localization = Test.Start("test");
    CHECK(Localization.GetText(MakeCoins(2)) == "[2 coins]");
    CHECK(Localization.GetText(MTEXT("Menu.Hi", "Hi {Name}").With("Name", FText::FromSource("Ana", "Names"))) == "[Hî [Åñå å] å]");
    CHECK(Localization.GetText(FText::FromSource("", "Items")).IsEmpty());
    CHECK(Localization.GetLanguages().Num() == 1);
}
