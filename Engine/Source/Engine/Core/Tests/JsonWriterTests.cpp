#include "Core/Json/Libraries/LJsonWriterLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("The JSON writer escapes strings and builds arrays and objects")
{
    CHECK(LJsonWriterLibrary::String("a\"b\\c\r\n\x01") == "\"a\\\"b\\\\c\\r\\n\\u0001\"");
    CHECK(LJsonWriterLibrary::Number(1.5) == "1.5");
    CHECK(LJsonWriterLibrary::Number(1.0 / 0.0) == "null");
    const TArray<FString> Values = {LJsonWriterLibrary::Integer(1), LJsonWriterLibrary::Bool(false), LJsonWriterLibrary::Null()};
    CHECK(LJsonWriterLibrary::Array(Values) == "[1,false,null]");
    const TArray<FJsonField> Fields = {{"ok", LJsonWriterLibrary::Bool(true)}, {"message", LJsonWriterLibrary::String("done")}};
    CHECK(LJsonWriterLibrary::Object(Fields) == "{\"ok\":true,\"message\":\"done\"}");
}
