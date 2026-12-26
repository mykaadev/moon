#include "Core/Toml/Libraries/LTomlWriterLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("The TOML writer quotes what needs quoting, and nothing else")
{
    CHECK(LTomlWriterLibrary::Key("BuildConfiguration") == "BuildConfiguration");
    CHECK(LTomlWriterLibrary::Key("/home/me/Game.project") == "\"/home/me/Game.project\"");
    CHECK(LTomlWriterLibrary::String("say \"hi\"\\\n") == "\"say \\\"hi\\\"\\\\\\n\"");
    CHECK(LTomlWriterLibrary::String("\x01") == "\"\\u0001\"");
    CHECK(LTomlWriterLibrary::Line("Count", LTomlWriterLibrary::Integer(42)) == "Count = 42\n");
    CHECK(LTomlWriterLibrary::Table("Asset", true) == "[Asset]\n");
    CHECK(LTomlWriterLibrary::Table("Asset") == "\n[Asset]\n");
    const TArray<FString> Names = {"a", "b c"};
    CHECK(LTomlWriterLibrary::Strings(Names) == "[\"a\", \"b c\"]");
    CHECK(LTomlWriterLibrary::Bool(true) == "true");
}
