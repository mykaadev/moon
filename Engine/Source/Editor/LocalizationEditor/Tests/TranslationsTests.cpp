#include "MTranslationsTest.h"

static constexpr FStringView Code = "auto A = MTEXT(\"Hud.Play\", \"Play\");\nauto B = MTEXT(\"Hud.Coins\", \"{Count} coins\");\nauto C = MTEXT(\"Menu.Quit\", \"Quit\");\n";
static constexpr FStringView French = "# By two people\n\n[Language]\nCode = \"fr\"\nName = \"Français\"\n\n"
                                      "[Texts.\"Hud.Play\"]\nSource = \"Play\"\nText = \"Jouer\"\nPlace = \"Game.cpp\"\n";

TEST_CASE("Translations: what others write to the file meanwhile is joined text by text")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "Lancer").IsOk());
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    Test.Write("French", FString(French).Replace("Jouer", "Jouons") + "\n[Texts.\"Hud.Coins\"]\nSource = \"{Count} coins\"\nText = \"{Count} sous\"\n");
    Translations.Finish();
    CHECK(Test.GetWords("fr", "Hud.Coins") == "{Count} sous");
    CHECK(Test.GetWords("fr", "Hud.Play") == "Lancer");
    CHECK(Test.GetWords("fr", "Menu.Quit") == "Quitter");
    const TArray<FString> Messages = Translations.TakeMessages();
    REQUIRE(Messages.Num() == 1);
    CHECK(Messages[0].Contains("1 text"));
    for (const FStringView Words : {"{Count} sous", "Lancer", "Quitter"})
    {
        CHECK(Test.Read("French").Contains(Words));
    }

    // Theirs is one step back, and the steps before it do not write over it
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Test.GetWords("fr", "Hud.Play") == "Jouons");
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Test.GetWords("fr", "Menu.Quit").IsEmpty());
    CHECK(Translations.Undo().IsError());
    CHECK(Test.GetWords("fr", "Hud.Play") == "Jouons");
}

TEST_CASE("Translations: a file that nobody can read is never written to, and changes wait for it")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    const FString Damaged = FString(French) + "<<<<<<< HEAD\n";
    {
        MTranslations& Translations = Test.Open();
        REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
        Test.Write("French", Damaged);
        Translations.Finish();
        CHECK(Translations.TakeMessages().Num() == 1);
        CHECK_FALSE(Translations.Find("fr")->bRead);
        CHECK_FALSE(Translations.Find("fr")->Problem.IsEmpty());
        CHECK(Translations.SetTranslation("fr", "Hud.Play", "Lancer").IsError());
        CHECK(Translations.Undo().IsError());
        CHECK(Test.GetWords("fr", "Menu.Quit") == "Quitter");
    }
    Test.Close();
    CHECK(Test.Read("French") == Damaged);
    {
        // Still damaged at the next start
        const MTranslations& Translations = Test.Open();
        REQUIRE(Translations.GetLanguages().Num() == 1);
        CHECK_FALSE(Translations.GetLanguages()[0].IsLanguage());
    }
    Test.Close();
    CHECK(Test.Read("French") == Damaged);

    // Repaired, the change is back, and Undo can take it away
    MTranslations& Translations = Test.Open();
    Test.Write("French", French);
    Translations.Finish();
    CHECK(Test.GetWords("fr", "Menu.Quit") == "Quitter");
    CHECK(Test.Read("French").Contains("Quitter"));
    REQUIRE(Translations.GetUndo() != nullptr);
    REQUIRE(Translations.Undo().IsOk());
    Test.Open();
    CHECK(Test.GetWords("fr", "Menu.Quit").IsEmpty());
}

TEST_CASE("Translations: Undo finds a translation that went along with its text since then")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    const auto Rename = [&Test, &Translations](FStringView From, FStringView To)
    {
        Test.WriteCode(FString(Code).Replace(From, To));
        Translations.Refresh();
        Translations.Finish();
    };
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    Rename("Menu.Quit", "Menu.Leave");
    CHECK(Test.GetWords("fr", "Menu.Leave") == "Quitter");
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Test.GetWords("fr", "Menu.Leave").IsEmpty());
    REQUIRE(Translations.Redo().IsOk());
    CHECK(Test.GetWords("fr", "Menu.Leave") == "Quitter");
    Translations.Finish();
    CHECK(Test.Read("French").Contains("[Texts.\"Menu.Leave\"]"));
    CHECK_FALSE(Test.Read("French").Contains("Menu.Quit"));
    REQUIRE(Translations.Undo().IsOk());

    // One that comes back after its text got another id goes there too
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "").IsOk());
    Rename("Hud.Play", "Menu.Play");
    CHECK(Test.GetWords("fr", "Menu.Play").IsEmpty());
    REQUIRE(Translations.Undo().IsOk());
    Translations.Finish();
    CHECK(Test.GetWords("fr", "Menu.Play") == "Jouer");
    CHECK(Translations.Find("fr")->Status.Unused.IsEmpty());
    REQUIRE(Translations.Redo().IsOk());
    CHECK(Test.GetWords("fr", "Menu.Play").IsEmpty());
}
