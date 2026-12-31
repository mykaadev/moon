#include "Core/Strings/Libraries/LTabbedTextLibrary.h"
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

TEST_CASE("Cells for a spreadsheet read back as they were written")
{
    const TArray<TArray<FString>> Rows = {{"Name", "Text"}, {"Iron", "Two\nlines"}, {"Tab\there", "Said \"yes\""}, {"Empty", ""}};
    CHECK(LTabbedTextLibrary::Read(LTabbedTextLibrary::Write(Rows)) == Rows);

    // As Excel copies it: with the line ends of Windows, and one after the last row
    CHECK(LTabbedTextLibrary::Read("Name\tPrice\r\nIron\t2\r\n") == TArray<TArray<FString>>({{"Name", "Price"}, {"Iron", "2"}}));
}
