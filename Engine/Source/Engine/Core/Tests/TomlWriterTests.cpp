#include "Toml/Library/FTomlWriter.h"

#include <doctest/doctest.h>

TEST_CASE("The TOML writer quotes what needs quoting, and nothing else")
{
    CHECK(FTomlWriter::Key("BuildConfiguration") == "BuildConfiguration");
    CHECK(FTomlWriter::Key("/home/me/Game.project") == "\"/home/me/Game.project\"");
    CHECK(FTomlWriter::String("say \"hi\"\\\n") == "\"say \\\"hi\\\"\\\\\\n\"");
    CHECK(FTomlWriter::String("\x01") == "\"\\u0001\"");
    CHECK(FTomlWriter::Line("Count", FTomlWriter::Integer(42)) == "Count = 42\n");
    CHECK(FTomlWriter::Table("Asset", true) == "[Asset]\n");
    CHECK(FTomlWriter::Table("Asset") == "\n[Asset]\n");
    const TArray<FString> Names = {"a", "b c"};
    CHECK(FTomlWriter::Strings(Names) == "[\"a\", \"b c\"]");
    CHECK(FTomlWriter::Bool(true) == "true");
}
