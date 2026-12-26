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
