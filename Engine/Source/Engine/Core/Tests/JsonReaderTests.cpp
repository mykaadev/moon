#include "Core/Json/Libraries/LJsonReaderLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("JSON reads into the values it holds, and writes back the same")
{
    const FStringView Text = R"({"id":7,"on":true,"none":null,"list":[1.5,-2e3,"a\nb"],"in":{"deep":[]}})";
    const TResult<FJsonValue> Read = LJsonReaderLibrary::Read(Text);
    REQUIRE(Read.IsOk());
    CHECK(Read->Type == EJsonType::Object);
    CHECK(Read->Find("id")->Text == "7");
    CHECK(Read->Find("on")->Type == EJsonType::Bool);
    CHECK(Read->Find("none")->Type == EJsonType::Null);
    CHECK(Read->Find("list")->Items.Num() == 3);
    CHECK(Read->Find("list")->Items[1].Text == "-2e3");
    CHECK(Read->Find("list")->Items[2].Text == "a\nb");
    CHECK(Read->Find("missing") == nullptr);
    CHECK(Read->FindText("id").IsEmpty());
    CHECK(Read->ToText() == Text);
    CHECK(LJsonReaderLibrary::Read(" [ 1 , 2 ]\n")->ToText() == "[1,2]");
}

TEST_CASE("JSON escapes become their characters, and half a character becomes the sign for an unknown one")
{
    CHECK(LJsonReaderLibrary::Read(R"("\u00e9\u20AC\ud83d\ude00")")->Text == "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80");
    CHECK(LJsonReaderLibrary::Read(R"("\ud83dx")")->Text == "\xEF\xBF\xBDx");
    CHECK(LJsonReaderLibrary::Read(R"("\ude00")")->Text == "\xEF\xBF\xBD");
    CHECK(LJsonReaderLibrary::Read(R"("\"\\\/\t")")->Text == "\"\\/\t");
}

TEST_CASE("JSON that is broken gives an error and nothing else")
{
    for (const char* Text : {"", " ", "{", "[1,", "[1 2]", "{\"a\" 1}", "{a:1}", "{\"a\":1,}", "\"open", "\"\\x\"", "\"\\u12\"", "01",
             "1.", "-", "+1", ".5", "1e", "nul", "tru", "1 2", "\"a\nb\"", "'a'"})
    {
        CAPTURE(Text);
        CHECK(LJsonReaderLibrary::Read(Text).IsError());
    }
    FString Deep;
    for (int32 Index = 0; Index < 100000; ++Index)
    {
        Deep.AppendChar('[');
    }
    CHECK(LJsonReaderLibrary::Read(Deep).IsError());
}
