#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"
#include "MTranslationsTest.h"

static constexpr FStringView ListCode = "auto A = MTEXT(\"Hud.Coins\", \"{Count} coins\");\nauto B = MTEXT(\"Hud.Play\", \"Play\");\nauto C = MTEXT(\"Hud.Score\", \"{Score}\");\n"
                                        "auto D = MTEXT(\"Menu.Main.Quit\", \"Quit\");\nauto E = MTEXT(\"Menu.Title\", \"Moon\");\n";
static constexpr FStringView ListFrench = "[Language]\nCode = \"fr\"\nName = \"Français\"\n\n"
                                          "[Texts.\"Hud.Coins\"]\nSource = \"{Count} coins\"\nText = \"des sous\"\n\n"
                                          "[Texts.\"Hud.Play\"]\nSource = \"Start\"\nText = \"Jouer\"\n\n"
                                          "[Texts.\"Old.Title\"]\nSource = \"Title\"\nText = \"Titre\"\n\n"
                                          "[Texts.\"Menu.Title\"]\nSource = \"Moon\"\nText = \"Lune\"\n";

/** The ids of List in one line */
static FString GetIds(const FTextList& List)
{
    return FString::Join(List.Ids, " ");
}

TEST_CASE("Text lists: a list has the texts of a category, in a state, with the searched words")
{
    MTranslationsTest Test(ListCode);
    Test.Add("French", ListFrench);
    MTranslations& Translations = Test.Open();
    FTextQuery Query;
    Query.Language = "fr";
    FTextList List;
    const auto Find = [&]()
    {
        CHECK(LTextListsLibrary::Update(List, Query, Translations, ""));
        CHECK_FALSE(LTextListsLibrary::Update(List, Query, Translations, ""));
        return GetIds(List);
    };
    CHECK(Find() == "Hud.Coins Hud.Play Hud.Score Menu.Title Menu.Main.Quit");
    Query.Category = "Menu";
    CHECK(Find() == "Menu.Title Menu.Main.Quit");
    Query.Filter = ETextFilter::Missing;
    CHECK(Find() == "Menu.Main.Quit");
    Query.Category.Clear();
    Query.Filter = ETextFilter::Changed;
    CHECK(Find() == "Hud.Play");
    Query.Filter = ETextFilter::Wrong;
    CHECK(Find() == "Hud.Coins");
    Query.Filter = ETextFilter::Unused;
    CHECK(Find() == "Old.Title");
    Query.Filter = ETextFilter::All;
    Query.Search = "LUNE";
    CHECK(Find() == "Menu.Title");
    Query.Search = "hud play";
    CHECK(Find() == "Hud.Play");
}

TEST_CASE("Text lists: only what nothing uses for sure can be removed, and it comes first")
{
    MTranslationsTest Test(FString(ListCode) + "auto F = MTEXT(\"Hud.\" NAME, \"Damaged\");\n");
    Test.Add("French", ListFrench);
    FTextQuery Query;
    Query.Language = "fr";
    Query.Filter = ETextFilter::Unused;
    FTextList List;
    CHECK(LTextListsLibrary::Update(List, Query, Test.Open(), ""));
    CHECK(GetIds(List) == "Old.Title");
    CHECK(List.RemovableCount == 0);

    // A window that opens with all of the code whole
    Test.WriteCode(ListCode);
    List = FTextList();
    CHECK(LTextListsLibrary::Update(List, Query, Test.Open(), ""));
    CHECK(GetIds(List) == "Old.Title");
    CHECK(List.RemovableCount == 1);
    REQUIRE(Test.Translations->RemoveUnused("fr", List.Ids).IsOk());
    CHECK(LTextListsLibrary::Update(List, Query, *Test.Translations, ""));
    CHECK(List.Ids.IsEmpty());
    CHECK(List.RemovableCount == 0);
}

TEST_CASE("Text lists: a text that was just translated stays in the list that it left")
{
    MTranslationsTest Test(ListCode);
    Test.Add("French", ListFrench);
    MTranslations& Translations = Test.Open();
    FTextQuery Query;
    Query.Language = "fr";
    Query.Filter = ETextFilter::Missing;
    FTextList List;
    CHECK(LTextListsLibrary::Update(List, Query, Translations, ""));
    REQUIRE(Translations.SetTranslation("fr", "Menu.Main.Quit", "Quitter").IsOk());
    CHECK_FALSE(LTextListsLibrary::Update(List, Query, Translations, "Menu.Main.Quit"));

    // Also when the code changed meanwhile, until another list is asked for
    Test.WriteCode(FString(ListCode) + "auto F = MTEXT(\"Menu.Back\", \"Back\");\n");
    Translations.Refresh();
    Translations.Finish();
    CHECK(LTextListsLibrary::Update(List, Query, Translations, "Menu.Main.Quit"));
    CHECK(GetIds(List) == "Menu.Back Menu.Main.Quit");
    Query.Category = "Menu";
    CHECK(LTextListsLibrary::Update(List, Query, Translations, "Menu.Main.Quit"));
    CHECK(GetIds(List) == "Menu.Back");
}

TEST_CASE("Text lists: the keys go to the texts beside one, and to the next that is left to do")
{
    MTranslationsTest Test(ListCode);
    Test.Add("French", ListFrench);
    MTranslations& Translations = Test.Open();
    FTextQuery Query;
    Query.Language = "fr";
    FTextList List;
    CHECK(LTextListsLibrary::Update(List, Query, Translations, ""));
    CHECK(LTextListsLibrary::FindBeside(List, "Hud.Coins", 1) == "Hud.Play");
    CHECK(LTextListsLibrary::FindBeside(List, "Hud.Coins", -1) == "Hud.Coins");
    CHECK(LTextListsLibrary::FindBeside(List, "Nothing", 1) == "Hud.Coins");
    CHECK(LTextListsLibrary::FindNextLeft(List, "Hud.Coins", Translations) == "Hud.Play");
    CHECK(LTextListsLibrary::FindNextLeft(List, "Hud.Play", Translations) == "Menu.Main.Quit");
    CHECK(LTextListsLibrary::FindNextLeft(List, "Menu.Main.Quit", Translations) == "Hud.Coins");
    CHECK(LTextListsLibrary::FindNextLeft(List, "", Translations) == "Hud.Coins");
    REQUIRE(Translations.SetTranslation("fr", "Hud.Play", "Jouer").IsOk());
    REQUIRE(Translations.SetTranslation("fr", "Hud.Coins", "{Count} sous").IsOk());
    CHECK(LTextListsLibrary::FindNextLeft(List, "Menu.Main.Quit", Translations).IsEmpty());
}

TEST_CASE("Text lists: the parts that go into a translation have the plural groups of its language")
{
    const auto GetParts = [](FStringView Source, FStringView Language)
    {
        const TArray<FString> Parts = LTextListsLibrary::GetParts(Source, Language);
        return FString::Join(Parts, " ");
    };
    CHECK(GetParts("Quit", "fr").IsEmpty());
    CHECK(GetParts("You found {Count} coins", "fr") == "{Count} {Count|one:|other:}");
    CHECK(GetParts("{Count} {Count|one:coin|other:coins}", "ru") == "{Count} {Count|one:|few:|many:|other:}");
    CHECK(GetParts("{Name} is ready", "ja") == "{Name}");
    CHECK(GetParts("{Who|female:She|other:They} won", "fr") == "{Who} {Who|female:|other:}");
}

TEST_CASE("Text lists: a translation reads with 1, with 5 and with the numbers between that its language tells apart")
{
    const auto GetExamples = [](FStringView Source, FStringView Translation, FStringView Language)
    {
        TArray<FString> Lines;
        for (const FTextExample& Example : LTextListsLibrary::GetExamples(Source, Translation, Language))
        {
            Lines.Add(FString::Format("{}: {}", Example.Number, Example.Words));
        }
        return FString::Join(Lines, "; ");
    };
    CHECK(GetExamples("{Count} coins", "", "fr").IsEmpty());
    CHECK(GetExamples("{Count} coins", "des pièces", "fr").IsEmpty());
    CHECK(GetExamples("{Who} won", "{Who|female:Elle|other:Ils}", "fr").IsEmpty());
    CHECK(GetExamples("{Who|female:She|other:They} won", "{Who} gagne", "fr").IsEmpty());

    // It shows what is wrong with a translation that has no plural yet
    CHECK(GetExamples("{Count} coins", "{Count} pièces", "fr") == "1: 1 pièces; 5: 5 pièces");
    CHECK(GetExamples("{Count} {Count|one:coin|other:coins} for {Name}", "{Count} pièces pour {Name}", "fr") == "1: 1 pièces pour {Name}; 5: 5 pièces pour {Name}");
    CHECK(GetExamples("{Count} coins for {Name}", "{Count} {Count|one:pièce|other:pièces} pour {Name}", "fr") == "1: 1 pièce pour {Name}; 5: 5 pièces pour {Name}");
    CHECK(GetExamples("{Count} coins", "{Count} {Count|one:монета|few:монеты|many:монет|other:монеты}", "ru") == "1: 1 монета; 2: 2 монеты; 5: 5 монет");
}
