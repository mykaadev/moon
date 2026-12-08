#include "Platform/Library/FPlatformPaths.h"

#include <doctest/doctest.h>

TEST_CASE("The running program knows its own path")
{
    const FString Path = FPlatformPaths::GetExecutablePath();
    REQUIRE_FALSE(Path.IsEmpty());
    CHECK(Path.StartsWith(FPlatformPaths::GetExecutableDirectory()));
    CHECK(Path.Contains("PlatformTests"));
}
