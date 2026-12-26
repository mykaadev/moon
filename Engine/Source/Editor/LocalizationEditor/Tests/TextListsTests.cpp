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
