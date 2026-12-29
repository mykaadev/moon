#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Logging/Interfaces/ILogListener.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"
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
        Meta.Id = Ids.FindOrAdd(Name);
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

#if !ENGINE_BUILD_SHIPPING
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
#endif
