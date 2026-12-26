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

TEST_CASE("A mark can go over several lines, with comments and more literals")
{
    CHECK(List("MTEXT (\n    \"Hud.\" /* the key */ \"Long\",\n    // The words\n    \"One \"\n    \"two, \"\n    \"three\")") == "Hud.Long=One two, three");
    CHECK(List("MTEXT(\"A.B\", \"One \\\ntwo\")") == "A.B=One two");
    CHECK(List("MTE\\\r\nXT(\"A.B\", \"Joined\") MTEXT(\"A.C\", \"Next\")") == "A.B=Joined; A.C=Next");
}

TEST_CASE("Words in code keep what their escapes mean")
{
    CHECK(List(R"code(MTEXT("A.B", "Say \"hi\"\tnow\\\n"))code") == "A.B=Say \"hi\"\tnow\\\n");
    CHECK(List(R"code(MTEXT("A.B", "\x41" "B\103\o{104}\x{45}"))code") == "A.B=ABCDE");
    CHECK(List(R"code(MTEXT("A.B", "\u00e9 \u{20AC} \U0001F600 \xC3\xA9"))code") == "A.B=\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x98\x80 \xC3\xA9");
    CHECK(List("MTEXT(\"A.B\", R\"(C:\\Games \"x\")\")") == "A.B=C:\\Games \"x\"");
    CHECK(List("MTEXT(\"A.B\", R\"end(a)\"\r\nb\\\n)end\" \" c\") MTEXT(\"A.C\", \"d\")") == "A.B=a)\"\nb\\\n c; A.C=d");
}

TEST_CASE("Marks in comments and in strings are no texts")
{
    CHECK(List("// MTEXT(\"A.B\", \"No\")\n/* MTEXT(\"A.C\", \"No\")\n*/ MTEXT(\"A.D\", \"Yes\")") == "A.D=Yes");
    CHECK(List("// joined \\\nMTEXT(\"A.B\", \"No\")\nMTEXT(\"A.C\", \"Yes\")") == "A.C=Yes");
    CHECK(List("Print(\"MTEXT(\\\"A.B\\\", \\\"No\\\")\"); Print(R\"(MTEXT(\"A.C\", \"No\"))\");").IsEmpty());
    CHECK(List("const char Quote = '\"'; const int32 Big = 1'000'000; MTEXT(\"A.B\", \"Yes\"); const char Other = '\\'';") == "A.B=Yes");
    CHECK(List("#error It's MTEXT\nMTEXT(\"A.B\", \"Yes\") MTEXTURE(\"A.C\", \"No\") MY_MTEXT(\"A.D\", \"No\")") == "A.B=Yes");
}

TEST_CASE("A mark that cannot be read is told with its line, and hides no other")
{
    CHECK(List("MTEXT(Key, \"Words\")\nMTEXT(\"A.B\", \"Yes\")") == "A.B=Yes; 1!");
    CHECK(List("\nMTEXT(\"A.B\", GetWords())") == "2!");
    CHECK(List("MTEXT(\"A.B\", L\"Wide\")") == "1!");
    CHECK(List("MTEXT(\"A.B\", u8R\"(Wide)\")") == "1!");
    CHECK(List("MTEXT(\"A.B\", \"Words\"_x)") == "1!");
    CHECK(List("MTEXT(\"A.B\")") == "1!");
    CHECK(List("MTEXT(\"A.B\", \"\")") == "1!");
    CHECK(List("MTEXT(\"NoCategory\", \"Words\")") == "1!");
    CHECK(List("MTEXT(\"A.B\", \"\\N{EURO SIGN}\")") == "1!");
    CHECK(List("MTEXT(\"A.B\", \"\\ud800\")") == "1!");
    CHECK(List("MTEXT(\"A.B\", \"No end\nMTEXT(\"A.C\", \"Yes\")") == "A.C=Yes; 1!");
    CHECK(List("MTEXT(\"A.B\", \"Words\"") == "1!");
    CHECK(List("MTEXT(\"A.B\", R\"(No end") == "1!");
}
