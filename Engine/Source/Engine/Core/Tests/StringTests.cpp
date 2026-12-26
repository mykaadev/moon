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
