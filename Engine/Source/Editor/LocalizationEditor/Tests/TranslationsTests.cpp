#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"
#include "MTranslationsTest.h"

static constexpr FStringView Code = "auto A = MTEXT(\"Hud.Play\", \"Play\");\nauto B = MTEXT(\"Hud.Coins\", \"{Count} coins\");\nauto C = MTEXT(\"Menu.Quit\", \"Quit\");\n";
static constexpr FStringView French = "# By two people\n\n[Language]\nCode = \"fr\"\nName = \"Français\"\n\n"
                                      "[Texts.\"Hud.Play\"]\nSource = \"Play\"\nText = \"Jouer\"\nPlace = \"Game.cpp\"\n";

TEST_CASE("Translations: a change is saved a second later, under the comment of its file, and does not come back as one of others")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.IsReady());
    REQUIRE(Translations.GetLanguages().Num() == 1);
    CHECK(Translations.GetTexts().Texts.Num() == 3);
    CHECK(Translations.GetCategoryCount() == 2);
    CHECK(Translations.Find("FR")->Status.Coverage[0].Missing == 2);
    const uint64 Joins = Translations.GetJoinCount();
    const uint64 Changes = Test.Assets->GetChangeCount();
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    CHECK(Translations.HasEdits());
    Test.Run(0.5f);
    CHECK(Test.Read("French") == French);
    Test.Run(3.0f);
    CHECK_FALSE(Translations.HasEdits());
    const FString Saved = Test.Read("French");
    CHECK(Saved == FString(French) + "\n[Texts.\"Menu.Quit\"]\nSource = \"Quit\"\nText = \"Quitter\"\nPlace = \"Game.cpp\"\n");

    // The watcher tells the write, which changes nothing here
    for (int32 Try = 0; Try < 300 && Test.Assets->GetChangeCount() == Changes; ++Try)
    {
        Test.Run(0.1f);
    }
    CHECK(Test.Assets->GetChangeCount() > Changes);
    Test.Run(1.0f);
    CHECK(Translations.GetJoinCount() == Joins);
    CHECK(Translations.TakeMessages().IsEmpty());
    CHECK(Test.Read("French") == Saved);
}

TEST_CASE("Translations: the counts after a change are those of a whole check")
{
    MTranslationsTest Test(Code, 0);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.SetTranslation("fr", "Hud.Coins", "des sous").IsOk());
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "").IsOk());
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    const FTranslationFile& File = *Translations.Find("fr");
    const TArray<FLanguage> Languages = {File.Language};
    const FLanguageStatus Whole = LLanguageJoinLibrary::Check(Translations.GetTexts(), File.Language, Languages, "en");
    REQUIRE(Whole.Coverage.Num() == File.Status.Coverage.Num());
    for (int32 Index = 0; Index < Whole.Coverage.Num(); ++Index)
    {
        CHECK(File.Status.Coverage[Index].Category == Whole.Coverage[Index].Category);
        CHECK(File.Status.Coverage[Index].Translated == Whole.Coverage[Index].Translated);
        CHECK(File.Status.Coverage[Index].Wrong == Whole.Coverage[Index].Wrong);
        CHECK(File.Status.Coverage[Index].Missing == Whole.Coverage[Index].Missing);
    }
    CHECK(Translations.SetTranslation("de", "Hud.Play", "Spielen").IsError());
    CHECK(Translations.SetTranslation("fr", "Hud.Gone", "Parti").IsError());
}

TEST_CASE("Translations: typing is one step to undo, and another text or a save starts the next")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    CHECK(Translations.GetUndo() == nullptr);
    for (const FStringView Words : {"Q", "Qu", "Quitter"})
    {
        REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", Words).IsOk());
    }
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "Lancer").IsOk());
    Test.Run(3.0f);
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "Lancez").IsOk());
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Test.GetWords("fr", "Hud.Play") == "Lancer");
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Test.GetWords("fr", "Hud.Play") == "Jouer");
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Test.GetWords("fr", "Menu.Quit").IsEmpty());
    CHECK(Translations.GetUndo() == nullptr);
    CHECK(Translations.Undo().IsOk());
    REQUIRE(Translations.Redo().IsOk());
    CHECK(Test.GetWords("fr", "Menu.Quit") == "Quitter");
    REQUIRE(Translations.SetTranslation("fr", "Hud.Coins", "{Count} sous").IsOk());
    CHECK(Translations.GetRedo() == nullptr);
    Test.Close();
    CHECK(Test.Read("French").Contains("Quitter"));
    CHECK(Test.Read("French").Contains("Jouer"));
    CHECK(Test.Read("French").Contains("{Count} sous"));
}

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

TEST_CASE("Translations: a save looks at the file first, also when nobody told that it changed")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    REQUIRE(LAssetFileLibrary::SaveData(Test.GetPath("French"), FString(French) + "\n[Texts.\"Hud.Coins\"]\nSource = \"{Count} coins\"\nText = \"{Count} sous\"\n").IsOk());
    Test.Close();
    CHECK(Test.Read("French").Contains("{Count} sous"));
    CHECK(Test.Read("French").Contains("Quitter"));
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

TEST_CASE("Translations: the changes of a file that was deleted are kept too")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    REQUIRE(Test.Open().SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    REQUIRE(LFileSystemLibrary::DeleteFile(Test.GetPath("French")).IsOk());
    Test.Close();
    CHECK_FALSE(LFileSystemLibrary::IsFile(Test.GetPath("French")));
    REQUIRE(Test.Assets->Rescan().IsOk());
    MTranslations& Translations = Test.Open();
    CHECK(Translations.GetLanguages().IsEmpty());
    REQUIRE(Translations.AddLanguage("fr", "").IsOk());
    CHECK(Test.GetWords("fr", "Menu.Quit") == "Quitter");
}

TEST_CASE("Translations: one that follows its text shows at once, and is saved with the next change or when asked")
{
    MTranslationsTest Test(FString(Code).Replace("Hud.Play", "Menu.Play"));
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    CHECK(Test.GetWords("fr", "Menu.Play") == "Jouer");
    CHECK(Translations.Find("fr")->MovedCount == 1);
    CHECK_FALSE(Translations.HasEdits());
    Test.Run(3.0f);
    CHECK(Test.Read("French") == French);
    Translations.SaveMoved();
    Translations.Finish();
    CHECK(Test.Read("French").Contains("Menu.Play"));
    CHECK_FALSE(Test.Read("French").Contains("Hud.Play"));
    CHECK(Translations.Find("fr")->MovedCount == 0);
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

TEST_CASE("Translations: a changed source text asks for a look, and the same words say that they still fit")
{
    MTranslationsTest Test(FString(Code).Replace("\"Play\"", "\"Play now\""));
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    CHECK(Translations.Find("fr")->Status.Coverage[0].Changed == 1);
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "Jouer").IsOk());
    CHECK(Translations.Find("fr")->Status.Coverage[0].Changed == 0);
    Translations.Finish();
    CHECK(Test.Read("French").Contains("Source = \"Play now\"\nText = \"Jouer\""));
}

TEST_CASE("Translations: what nothing uses stays until a person removes it")
{
    MTranslationsTest Test(Code);
    Test.Add("French", FString(French) + "\n[Texts.\"Old.Title\"]\nSource = \"Title\"\nText = \"Titre\"\n");
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.Find("fr")->Status.Unused.Num() == 1);
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());
    Translations.Finish();
    CHECK(Test.Read("French").Contains("Titre"));
    const FString Used = "Hud.Play";
    CHECK(Translations.RemoveUnused("fr", TArrayView<const FString>(&Used, 1)).IsError());
    const FString Old = "Old.Title";
    REQUIRE(Translations.RemoveUnused("fr", TArrayView<const FString>(&Old, 1)).IsOk());
    CHECK(Translations.Find("fr")->Status.Unused.IsEmpty());
    Translations.Finish();
    CHECK_FALSE(Test.Read("French").Contains("Titre"));
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Translations.Find("fr")->Status.Unused.Num() == 1);
    Translations.Finish();
    CHECK(Test.Read("French").Contains("Titre"));
}

TEST_CASE("Translations: a language is added once, and never over a file that is there")
{
    MTranslationsTest Test(Code);
    MTranslations& Translations = Test.Open();
    CHECK(Translations.GetLanguages().IsEmpty());
    for (const FStringView Bad : {"", "f r", "../fr", "test", "en"})
    {
        CHECK(Translations.AddLanguage(Bad, "").IsError());
    }
    REQUIRE(Translations.AddLanguage(" pt-br ", "").IsOk());
    REQUIRE(Translations.Find("pt-BR") != nullptr);
    CHECK(Translations.Find("pt-BR")->GetName() == "Português (Brasil)");
    CHECK(Translations.Find("pt-BR")->Status.Coverage[0].Missing == 3);
    CHECK(LFileSystemLibrary::IsFile(Test.GetPath("Portuguese (Brazil)")));
    CHECK(Translations.AddLanguage("pt-BR", "").IsError());
    REQUIRE(Translations.AddLanguage("tlh", "tlhIngan Hol").IsOk());
    CHECK(Translations.Find("tlh")->GetName() == "tlhIngan Hol");
    REQUIRE(LFileSystemLibrary::WriteTextFile(Test.GetPath("de"), "mine").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Test.GetPath("German"), "mine").IsOk());
    CHECK(Translations.AddLanguage("de", "").IsError());
    CHECK(*LFileSystemLibrary::ReadTextFile(Test.GetPath("German")) == "mine");
}

TEST_CASE("Translations: a language that the project has is known before its files were read")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations Translations = MTranslations(*Test.Assets, Test.Components, Test.Jobs);
    CHECK(Translations.AddLanguage("fr", "").IsError());
    CHECK_FALSE(LFileSystemLibrary::Exists(Test.GetPath("fr")));
    CHECK(Translations.GetTexts().Texts.Num() == 3);
}

TEST_CASE("Translations: a file that nobody can read gets no second one beside it")
{
    MTranslationsTest Test(Code);
    Test.Add("French", FString(French) + "<<<<<<< HEAD\n");
    Test.Add("English", "[Language]\nCode = \"en\"\n<<<<<<< HEAD\n");
    MTranslations& Translations = Test.Open();
    CHECK(Translations.AddLanguage("fr", "").IsError());
    CHECK_FALSE(LFileSystemLibrary::Exists(Test.GetPath("fr")));
    CHECK(Translations.SetNote("Hud.Play", "A button").IsError());
    CHECK_FALSE(LFileSystemLibrary::Exists(Test.GetPath("en")));

    // A file of another language that has the name is no reason
    Test.Add("German", "[Language]\nCode = \"gsw\"\nName = \"Schwiizerdütsch\"\n");
    MTranslations& Again = Test.Open();
    REQUIRE(Again.AddLanguage("de", "").IsOk());
    CHECK(LFileSystemLibrary::IsFile(Test.GetPath("de")));
}

TEST_CASE("Translations: a problem of another asset does not stop a new language")
{
    MTranslationsTest Test(Code);
    MTranslations& Translations = Test.Open();
    REQUIRE(LFileSystemLibrary::WriteTextFile(Test.GetPath("Damaged"), "mine").IsOk());
    REQUIRE(Test.Assets->Rescan().IsError());
    REQUIRE(Translations.AddLanguage("de", "").IsOk());
    CHECK(Translations.Find("de")->Status.Coverage[0].Missing == 3);
    REQUIRE(Translations.SetNote("Hud.Play", "A button").IsOk());
    CHECK(Translations.GetNote("Hud.Play") == "A button");
}

TEST_CASE("Translations: a note for translators goes into the file of the source language, which is made for the first one")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    CHECK_FALSE(Translations.GetSource().Asset.IsValid());
    REQUIRE(Translations.SetNote("Hud.Coins", "Shows when a chest opens").IsOk());
    CHECK(Translations.GetNote("Hud.Coins") == "Shows when a chest opens");
    CHECK(Translations.GetSource().GetName() == "English");
    CHECK(Translations.GetLanguages().Num() == 1);
    Translations.Finish();
    CHECK(Test.Read("English").Contains("Note = \"Shows when a chest opens\""));
    REQUIRE(Translations.Undo().IsOk());
    CHECK(Translations.GetNote("Hud.Coins").IsEmpty());
    REQUIRE(Translations.Redo().IsOk());
    Test.Open();
    CHECK(Test.Translations->GetNote("Hud.Coins") == "Shows when a chest opens");
}

TEST_CASE("Translations: of two files with one language, the second says so and is left alone")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    Test.Add("FrenchToo", FString(French).Replace("Jouer", "Joue"));
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.GetLanguages().Num() == 2);
    CHECK(Test.GetWords("fr", "Hud.Play") == "Jouer");
    const FTranslationFile* const Second = Translations.GetLanguages().FindByPredicate([](const FTranslationFile& File)
    {
        return !File.IsLanguage();
    });
    REQUIRE(Second != nullptr);
    CHECK(Second->Twin == "Content/Languages/French");
    const FString Before = Test.Read("FrenchToo");
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "Lancer").IsOk());
    Translations.Finish();
    CHECK(Test.Read("FrenchToo") == Before);
}

TEST_CASE("Translations: a language has the words of the one around it until it gets its own")
{
    MTranslationsTest Test(Code);
    Test.Add("Portuguese", "[Language]\nCode = \"pt\"\nName = \"Português\"\n");
    Test.Add("Brazil", "[Language]\nCode = \"pt-BR\"\nName = \"Português (Brasil)\"\n");
    MTranslations& Translations = Test.Open();
    const auto CountMissing = [&Translations](FStringView Language)
    {
        return Translations.Find(Language)->Status.Coverage[0].Missing;
    };
    CHECK(CountMissing("pt-BR") == 3);
    REQUIRE(Translations.SetTranslation("pt", "Hud.Play", "Jogar").IsOk());
    CHECK(CountMissing("pt") == 2);
    CHECK(CountMissing("pt-BR") == 2);
    REQUIRE(Translations.SetTranslation("pt-BR", "Menu.Quit", "Sair").IsOk());
    CHECK(CountMissing("pt") == 2);
    CHECK(CountMissing("pt-BR") == 1);
    REQUIRE(Translations.Undo().IsOk());
    REQUIRE(Translations.Undo().IsOk());
    CHECK(CountMissing("pt-BR") == 3);
}

TEST_CASE("Translations: a file that the system does not let us write keeps its changes for another try")
{
    MTranslationsTest Test(Code);
    Test.Add("French", French);
    MTranslations& Translations = Test.Open();
    REQUIRE(Translations.SetTranslation("fr", "Menu.Quit", "Quitter").IsOk());

    // A folder in its place cannot be read as a file
    const FString Path = Test.GetPath("French");
    REQUIRE(LFileSystemLibrary::Move(Path, Path + ".away").IsOk());
    REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
    Translations.Finish();
    CHECK(Translations.HasEdits());
    CHECK_FALSE(Translations.Find("fr")->Problem.IsEmpty());
    REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(Path).IsOk());
    REQUIRE(LFileSystemLibrary::Move(Path + ".away", Path).IsOk());
    Translations.Finish();
    CHECK_FALSE(Translations.HasEdits());
    CHECK(Translations.Find("fr")->Problem.IsEmpty());
    CHECK(Test.Read("French").Contains("Quitter"));
}
