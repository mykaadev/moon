#include "Strings/Data/FTextArgument.h"
#include "Strings/FText.h"
#include "Strings/Library/FPluralRules.h"
#include "Strings/Library/FTextFormat.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>

/** Text with Count and Name filled in, where Name has the form Form */
static FString Fill(FStringView Text, FStringView Language, FStringView Count, FStringView Name = "Ana", FStringView Form = "")
{
    return FTextFormat::Format(Text, Language, [Count, Name, Form](FStringView Asked)
    {
        FTextValue Value;
        Value.Words = FString(Asked == "Count" ? Count : Name);
        Value.Form = FString(Asked == "Name" ? Form : FStringView());
        return Asked == "Count" || Asked == "Name" ? TOptional<FTextValue>(Value) : TOptional<FTextValue>();
    });
}

/** The plural groups of Numbers in Language, with spaces between them */
static FString GetGroups(FStringView Language, std::initializer_list<FStringView> Numbers)
{
    FString Groups;
    for (const FStringView Number : Numbers)
    {
        Groups += Groups.IsEmpty() ? "" : " ";
        Groups += FPluralRules::GetGroup(Language, Number);
    }
    return Groups;
}

TEST_CASE("A text keeps its key, its source text and its values")
{
    const FText Found = MTEXT("Hud.Coins.Found", "You found {Count} coins");
    CHECK(Found.GetKey() == "Hud.Coins.Found");
    CHECK(Found.GetCategory() == "Hud.Coins");
    CHECK(Found.GetSource() == "You found {Count} coins");
    CHECK(Found.GetId() == "Hud.Coins.Found");
    CHECK(Found.FindArgument("Count") == nullptr);

    // Each call gives a new text, and the last value of a name counts
    const FText Three = Found.With("Count", 7).With("Count", 3);
    REQUIRE(Three.FindArgument("Count") != nullptr);
    CHECK(Three.FindArgument("Count")->Value == "3");
    CHECK(Found.FindArgument("Count") == nullptr);
    CHECK(Found.With("Count", 0.1f).FindArgument("Count")->Value == "0.1");
    CHECK(Found.With("Count", FString("many")).FindArgument("Count")->Value == "many");
    CHECK(Found.With("Count", "many") == Found.With("Count", FString("many")));

    // A value can have a form, which is a part of what the text says
    const FText Ready = MTEXT("Hud.Ready", "{Name} is ready");
    CHECK(Ready.With("Name", "Ana", "female").FindArgument("Name")->Value == "Ana");
    CHECK(Ready.With("Name", "Ana", "female").FindArgument("Name")->Form == "female");
    CHECK(Ready.With("Name", FText::FromSource("Ana", "Names"), "female").FindArgument("Name")->Form == "female");
    CHECK_FALSE(Ready.With("Name", "Ana", "female") == Ready.With("Name", "Ana"));

    CHECK(FText().IsEmpty());
    CHECK(FText().GetSource().IsEmpty());
    CHECK(FTextLiteral::IsKey("Hud.Coins_2-a"));
    CHECK_FALSE(FTextLiteral::IsKey("Coins"));
    CHECK_FALSE(FTextLiteral::IsKey("Hud..Coins"));
    CHECK_FALSE(FTextLiteral::IsKey("Hud."));
    CHECK_FALSE(FTextLiteral::IsKey("Hud.Two words"));
}

TEST_CASE("Texts compare by what they say, with the texts inside them")
{
    const auto Make = [](FStringView Item)
    {
        return MTEXT("Hud.Took", "You took {Item}").With("Item", FText::FromSource(Item, "Items.Names"));
    };
    const FText Rope = Make("Rope");
    const FText Copy = Rope;
    CHECK(Copy == Rope);
    CHECK(Make("Rope") == Rope);
    CHECK_FALSE(Make("Oar") == Rope);
    CHECK_FALSE(FText() == Rope);
    CHECK(FText() == FText());
    CHECK_FALSE(FText::FromSource("Open", "Doors") == FText::FromSource("Open", "Menu"));
}

TEST_CASE("A text without a key is named by its category and its words, the same on every computer")
{
    const FText Rope = FText::FromSource("Rope", "Items.Names");
    CHECK(Rope.GetKey().IsEmpty());
    CHECK(Rope.GetCategory() == "Items.Names");
    CHECK(Rope.GetId() == FText::MakeId("Items.Names", "Rope"));
    CHECK(FText::MakeId("Items.Names", "") == "Items.Names#ef46db3751d8e999");
    CHECK_FALSE(FText::MakeId("Items.Names", "Rope") == FText::MakeId("Items.Names", "Ropes"));
    CHECK_FALSE(FText::MakeId("Items.Names", "Rope") == FText::MakeId("Shop", "Rope"));
}

TEST_CASE("Placeholders take their values by name, and unknown ones stay")
{
    CHECK(Fill("{Count} for {Name}, {Count}!", "en", "3") == "3 for Ana, 3!");
    CHECK(Fill("{Health.Current} {Score}", "en", "3") == "{Health.Current} {Score}");
    CHECK(Fill("{Points|one:point|other:points}", "en", "3") == "{Points|one:point|other:points}");
    CHECK(Fill("An open { brace", "en", "3") == "An open { brace");
    CHECK(Fill("A close } then {Count}", "en", "3") == "A close } then 3");
    CHECK(Fill("", "en", "3").IsEmpty());

    // The braces of a value are only words
    CHECK(Fill("{Name}", "en", "3", "{Count}") == "{Count}");
}

TEST_CASE("A choice takes its exact option, then the plural group, then other")
{
    const FStringView Coins = "{Count} {Count|one:coin|other:coins}";
    CHECK(Fill(Coins, "en", "1") == "1 coin");
    CHECK(Fill(Coins, "en", "0") == "0 coins");
    CHECK(Fill(Coins, "fr", "0") == "0 coin");
    const FStringView Nothing = "{Count|0:no coins|1:a single coin|one:one coin|other:some coins}";
    CHECK(Fill(Nothing, "en", "0") == "no coins");
    CHECK(Fill(Nothing, "fr", "1") == "a single coin");
    CHECK(Fill(Nothing, "en", "21") == "some coins");

    // The form of a value counts in its place
    const FStringView Ready = "{Name} {Name|female:est prête|other:est prêt}";
    CHECK(Fill(Ready, "fr", "1", "Ana", "female") == "Ana est prête");
    CHECK(Fill(Ready, "fr", "1", "Marc", "male") == "Marc est prêt");
    CHECK(Fill(Ready, "fr", "1", "Ana") == "Ana est prêt");
    CHECK(Fill("{Name|Ana:you|other:somebody}", "fr", "1", "Ana") == "you");

    // Words keep their colons and spaces, and may be empty
    CHECK(Fill("{Count|one: a: b |other:}", "en", "1") == " a: b ");
    CHECK(Fill("{Count|one: a: b |other:}", "en", "2").IsEmpty());
    CHECK(Fill("{Count|one:coin}", "en", "2") == "{Count|one:coin}");
    CHECK(Fill("{Name|one:a|other:b}", "en", "2", "") == "b");
}

TEST_CASE("Each language groups numbers in its own way")
{
    CHECK(GetGroups("en", {"0", "1", "2", "-1", "1.0", "1.5"}) == "other one other one other other");
    CHECK(GetGroups("de", {"0", "1", "2", "1.0"}) == "other one other other");
    CHECK(GetGroups("nl", {"0", "1", "2", "1.0"}) == "other one other other");
    CHECK(GetGroups("it", {"0", "1", "1.0", "1000000", "1000001"}) == "other one other many other");
    CHECK(GetGroups("es", {"0", "1", "1.0", "1.5", "2000000"}) == "other one one other many");
    CHECK(GetGroups("fr", {"0", "1", "1.5", "2", "1000000", "1000000.5"}) == "one one one other many other");
    CHECK(GetGroups("fr-CA", {"0", "2"}) == "one other");
    CHECK(GetGroups("pt", {"0", "1", "1.5", "2", "1000000"}) == "one one one other many");
    CHECK(GetGroups("pt-BR", {"0", "1"}) == "one one");
    CHECK(GetGroups("pt-PT", {"0", "1", "1.5", "1000000"}) == "other one other many");
    CHECK(GetGroups("pl", {"0", "1", "2", "4", "5", "12", "14", "21", "22", "25", "112", "1.5"})
        == "many one few few many many many many few many many other");
    CHECK(GetGroups("cs", {"0", "1", "2", "4", "5", "22", "1.0"}) == "other one few few other other many");
    for (const FStringView Language : {FStringView("ru"), FStringView("uk")})
    {
        CHECK(GetGroups(Language, {"0", "1", "2", "4", "5", "11", "12", "21", "22", "25", "111", "101", "1.0"})
            == "many one few few many many many one few many many one other");
    }
    for (const FStringView Language : {FStringView("hr"), FStringView("sr"), FStringView("bs")})
    {
        CHECK(GetGroups(Language, {"0", "1", "2", "4", "5", "11", "12", "21", "22", "1.0", "1.1", "0.2"})
            == "other one few few other other other one few other one few");
    }
    CHECK(GetGroups("sl", {"0", "1", "2", "3", "4", "5", "101", "102", "1.0"}) == "other one two few few other one two few");
    CHECK(GetGroups("lt", {"0", "1", "2", "9", "10", "11", "21", "1.0", "1.5"}) == "other one few few other other one one many");
    CHECK(GetGroups("lv", {"0", "1", "2", "10", "11", "21", "1.0", "0.1", "0.11", "1.5"}) == "zero one other zero zero one one one zero other");
    CHECK(GetGroups("ro", {"0", "1", "2", "19", "20", "101", "119", "120", "1.5"}) == "few one few few other few few other few");
    CHECK(GetGroups("tr", {"0", "1", "1.0", "2"}) == "other one one other");
    CHECK(GetGroups("ja", {"0", "1", "2"}) == "other other other");

    // Every other language, and a number that is longer than any integer
    CHECK(GetGroups("xx", {"0", "1", "2"}) == "other one other");
    CHECK(GetGroups("ru", {"99999999999999999999999"}) == "other");
    for (const FStringView Word : {"", "-", ".", "1.", ".5", "1.2.3", "Ana", "12 coins", "1e5"})
    {
        CHECK(FPluralRules::GetGroup("en", Word).IsEmpty());
    }
}

TEST_CASE("The placeholders and the mistakes of a text are listed")
{
    const TArray<FString> Names = FTextFormat::GetPlaceholders("{Count} {Count|one:coin|other:coins} for {Name}");
    CHECK(Names == TArray<FString>({"Count", "Name"}));
    CHECK(FTextFormat::FindMistakes("{Count} {Count|one:coin|other:coins}").IsEmpty());
    CHECK(FTextFormat::FindMistakes("No braces").IsEmpty());

    const auto GetMistake = [](FStringView Text)
    {
        const TArray<FString> Mistakes = FTextFormat::FindMistakes(Text);
        REQUIRE(Mistakes.Num() == 1);
        return Mistakes[0];
    };
    CHECK(GetMistake("You found {Count coins").Contains("no } after"));
    CHECK(GetMistake("You found Count} coins").Contains("no { before"));
    CHECK(GetMistake("{Count {Name}").Contains("a second {"));
    CHECK(GetMistake("{}").Contains("no name"));
    CHECK(GetMistake("{Count|one:coin}").Contains("no option other"));
    CHECK(GetMistake("{Count|coin|other:coins}").Contains("such as one:coin"));
    CHECK(GetMistake("{Count|one:a|one:b|other:c}").Contains("two options named one"));
}
