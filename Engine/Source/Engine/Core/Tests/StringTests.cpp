#include "Core/Strings/Libraries/LCharLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "TestHelpers.h"

TEST_CASE("FString builds and compares text")
{
    FString Greeting = "Hello";
    Greeting += ", ";
    Greeting += FString("World");
    Greeting += '!';
    CHECK(Greeting == "Hello, World!");
    CHECK(Greeting.Len() == 13);

    const FString Joined = FString("a") + "b" + FStringView("c") + FString("d");
    CHECK(Joined == "abcd");
    CHECK("x" + FString("y") == "xy");

    CHECK(FString("abc") < FString("abd"));
    CHECK(FString().IsEmpty());
    CHECK(FString(nullptr).IsEmpty());
}

TEST_CASE("FString::Format uses compile-time checked format strings")
{
    CHECK(FString::Format("{} has {} points", FString("Alice"), 42) == "Alice has 42 points");
    CHECK(FString::Format("{:.2f}", 3.14159) == "3.14");
    CHECK(FString::Format("[{}]", FStringView("view")) == "[view]");
}

TEST_CASE("FString searching")
{
    const FString Text = "The quick brown fox";
    CHECK(Text.StartsWith("The"));
    CHECK(Text.StartsWith("the", ECaseSensitivity::Insensitive));
    CHECK_FALSE(Text.StartsWith("the"));
    CHECK(Text.EndsWith("fox"));
    CHECK(Text.Contains("brown"));
    CHECK(Text.Find("o") == 12);
    CHECK(Text.FindLast("o") == 17);
    CHECK(Text.Find("cat") == IndexNone);
    CHECK(Text.Equals("THE QUICK BROWN FOX", ECaseSensitivity::Insensitive));
}

TEST_CASE("FString pieces")
{
    const FString Text = "Hello, World";
    CHECK(Text.Left(5) == "Hello");
    CHECK(Text.Right(5) == "World");
    CHECK(Text.Mid(7, 3) == "Wor");
    CHECK(Text.Mid(7) == "World");
    CHECK(Text.LeftChop(7) == "Hello");
    CHECK(Text.RightChop(7) == "World");
    CHECK(Text.Left(100) == Text);
    CHECK(Text.Mid(100).IsEmpty());
    CHECK(FString("  padded \n").TrimStartAndEnd() == "padded");
    CHECK(Text.ToUpper() == "HELLO, WORLD");
    CHECK(Text.ToLower() == "hello, world");
}

TEST_CASE("FString replace, split and join")
{
    CHECK(FString("a-b-c").Replace("-", "+") == "a+b+c");
    CHECK(FString("Name: {{Name}}").Replace("{{Name}}", "Sandbox") == "Name: Sandbox");
    CHECK(FString("aAa").Replace("a", "x", ECaseSensitivity::Insensitive) == "xxx");

    CHECK(FString("a,b,,c").Split(",") == TArray<FString>{"a", "b", "", "c"});
    CHECK(FString("a,b,,c").Split(",", true) == TArray<FString>{"a", "b", "c"});
    CHECK(FString("one").Split(",") == TArray<FString>{"one"});

    const TArray<FString> Parts = {"a", "b", "c"};
    CHECK(FString::Join(Parts, ", ") == "a, b, c");
    CHECK(FString::Join(TArrayView<const FString>(), ", ").IsEmpty());
}

TEST_CASE("FString number conversion")
{
    CHECK(FString("42").ToInt64() == 42);
    CHECK(FString("-7").ToInt64() == -7);
    CHECK_FALSE(FString("4x").ToInt64().IsSet());
    CHECK_FALSE(FString("").ToInt64().IsSet());
    REQUIRE(FString("2.5").ToDouble().IsSet());
    CHECK(FString("2.5").ToDouble().GetValue() == doctest::Approx(2.5));
}

TEST_CASE("FStringView views text without copying")
{
    constexpr FStringView Literal = "constexpr view";
    static_assert(Literal.Len() == 14);
    static_assert(Literal.StartsWith("const"));
    static_assert(Literal.Find("view") == 10);

    const FString Owner = "Owned text";
    const FStringView View = Owner;
    CHECK(View.Len() == Owner.Len());
    CHECK(View == "Owned text");
    CHECK(View.Mid(6) == "text");
    CHECK(View.FindChar('t') == 6);
    CHECK(View.FindLastChar('t') == 9);
}

TEST_CASE("A search finds what holds each of its words, in any order, in any of the texts")
{
    CHECK(LTextSearchLibrary::Matches("", {"Dark Rock"}));
    CHECK(LTextSearchLibrary::Matches("  ", {"Dark Rock"}));
    CHECK(LTextSearchLibrary::Matches("", {""}));
    CHECK_FALSE(LTextSearchLibrary::Matches("rock", {""}));
    CHECK(LTextSearchLibrary::Matches("ROCK", {"Dark Rock"}));
    CHECK(LTextSearchLibrary::Matches(" rock ", {"Dark Rock"}));
    CHECK(LTextSearchLibrary::Matches("rock  dark", {"Dark Rock"}));
    CHECK_FALSE(LTextSearchLibrary::Matches("rock light", {"Dark Rock"}));
    CHECK_FALSE(LTextSearchLibrary::Matches("darkrock", {"Dark Rock"}));
    CHECK(LTextSearchLibrary::Matches("shadow bias", {"render.ShadowOffset", "The bias of a light"}));
    CHECK_FALSE(LTextSearchLibrary::Matches("shadow bias", {"render.Shadow", "Offset"}));
}

TEST_CASE("Text reads as a number only when all of it is one")
{
    CHECK(FStringView("42").ToInt64() == 42);
    CHECK_FALSE(FStringView("42x").ToInt64().IsSet());
    CHECK(FStringView("-2147483647").ToInt32() == -2147483647);
    CHECK_FALSE(FStringView("2147483648").ToInt32().IsSet());
    CHECK_FALSE(FStringView("").ToDouble().IsSet());
    CHECK(FStringView("0.1").ToFloat() == 0.1f);
    CHECK_FALSE(FStringView("1e60").ToFloat().IsSet());
    CHECK(LCharLibrary::GetHexValue('b') == 11);
    CHECK(LCharLibrary::GetHexValue('F') == 15);
    CHECK(LCharLibrary::GetHexValue('g') == -1);
}

TEST_CASE("Text reads as on or off in eight words, in any capitals")
{
    for (const char* Word : {"true", "1", "on", "yes", "TRUE", "Yes"})
    {
        CAPTURE(Word);
        CHECK(FStringView(Word).ToBool() == true);
    }
    for (const char* Word : {"false", "0", "off", "no", "False", "NO"})
    {
        CAPTURE(Word);
        CHECK(FString(Word).ToBool() == false);
    }
    for (const char* Word : {"", "maybe", "2", "true ", "tru"})
    {
        CAPTURE(Word);
        CHECK_FALSE(FStringView(Word).ToBool().IsSet());
    }
}

TEST_CASE("A count reads with its digits grouped by threes and the word that fits it")
{
    CHECK(FString::FormatCount(1, "draw", "draws") == "1 draw");
    CHECK(FString::FormatCount(0, "draw", "draws") == "0 draws");
    CHECK(FString::FormatCount(12480, "triangle", "triangles") == "12,480 triangles");
    CHECK(FString::GroupDigits(999) == "999");
    CHECK(FString::GroupDigits(1000000) == "1,000,000");
    CHECK(FString::GroupDigits(-12480) == "-12,480");
    CHECK(FString::GroupDigits(-100) == "-100");
}
