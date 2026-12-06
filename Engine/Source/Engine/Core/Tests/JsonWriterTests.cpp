#include "Json/Library/FJsonWriter.h"

#include <doctest/doctest.h>

TEST_CASE("The JSON writer escapes strings and builds arrays and objects")
{
    CHECK(FJsonWriter::String("a\"b\\c\r\n\x01") == "\"a\\\"b\\\\c\\r\\n\\u0001\"");
    CHECK(FJsonWriter::Number(1.5) == "1.5");
    CHECK(FJsonWriter::Number(1.0 / 0.0) == "null");
    const TArray<FString> Values = {FJsonWriter::Integer(1), FJsonWriter::Bool(false), FJsonWriter::Null()};
    CHECK(FJsonWriter::Array(Values) == "[1,false,null]");
    const TArray<FJsonField> Fields = {{"ok", FJsonWriter::Bool(true)}, {"message", FJsonWriter::String("done")}};
    CHECK(FJsonWriter::Object(Fields) == "{\"ok\":true,\"message\":\"done\"}");
}
