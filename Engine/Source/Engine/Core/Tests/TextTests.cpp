#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>

/** Text with Count and Name filled in, where Name has the form Form */
static FString Fill(FStringView Text, FStringView Language, FStringView Count, FStringView Name = "Ana", FStringView Form = "")
{
    return LTextFormatLibrary::Format(Text, Language, [Count, Name, Form](FStringView Asked)
    {
        FTextValue Value;
        Value.Words = FString(Asked == "Count" ? Count : Name);
        Value.Form = FString(Asked == "Name" ? Form : FStringView());
        return Asked == "Count" || Asked == "Name" ? TOptional<FTextValue>(Value) : TOptional<FTextValue>();
    });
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

TEST_CASE("The mistakes of a translation are what its source text does not have")
{
    const auto Find = [](FStringView Source, FStringView Translation, FStringView Language)
    {
        const TArray<FString> Mistakes = LTextFormatLibrary::FindTranslationMistakes(Source, Translation, Language);
        return FString::Join(Mistakes, " ");
    };
    CHECK(Find("You found {Count} coins", "Tu as {Count} pieces", "fr").IsEmpty());
    CHECK(Find("Hello {Name}", "Bonjour", "fr") == "{Name} is not in the translation.");
    CHECK(Find("Hello {Name}", "Bonjour {Nom}", "fr") == "{Name} is not in the translation. {Nom} is not in the source text.");
    CHECK(Find("Hello {Name}", "Bonjour {Name", "fr").Contains("no } after"));

    // The same mistake in the source text is told there
    CHECK(Find("Half } done", "Half } done", "fr").IsEmpty());
}
