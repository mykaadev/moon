#include "Authoring/Texts/Libraries/LCodeTextsLibrary.h"

#include <doctest/doctest.h>

/** The texts of Code as "key=source", and "line!" for each mark that cannot be read */
static FString List(FStringView Code)
{
    const FFoundTexts Found = LCodeTextsLibrary::Find(Code);
    TArray<FString> Lines;
    for (const FFoundText& Text : Found.Texts)
    {
        Lines.Add(FString::Format("{}={}", Text.Key, Text.Source));
    }
    for (const FTextProblem& Problem : Found.Problems)
    {
        CHECK(Problem.bUnread);
        Lines.Add(FString::Format("{}!", Problem.Place.Line));
    }
    return FString::Join(Lines, "; ");
}

TEST_CASE("A mark in code gives its key, its category, its words and its line")
{
    const FFoundTexts Found = LCodeTextsLibrary::Find("\r\n// A game\r\nHud.Show(MTEXT(\"Hud.Coins.Found\", \"You found {Count} coins\").With(\"Count\", 3));\r\n");
    REQUIRE(Found.Texts.Num() == 1);
    CHECK(Found.Texts[0].Key == "Hud.Coins.Found");
    CHECK(Found.Texts[0].Category == "Hud.Coins");
    CHECK(Found.Texts[0].Source == "You found {Count} coins");
    CHECK(Found.Texts[0].Place.Line == 3);
    CHECK(Found.Problems.IsEmpty());
    CHECK(List("").IsEmpty());
    CHECK(List("int32 Texts = 0;").IsEmpty());
}
