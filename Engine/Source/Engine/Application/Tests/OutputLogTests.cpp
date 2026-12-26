#include "Application/OutputLog/Libraries/LOutputLogLibrary.h"

#include <doctest/doctest.h>

// Log lines for a test, each with its number as the message
class LTestLogLinesLibrary final
{
public: // Functions
    LTestLogLinesLibrary() = delete;

    /** Adds Count lines of Level to Data, numbered from First on */
    static void Add(FOutputLogData& Data, ELogLevel Level, int32 First, int32 Count)
    {
        FLogLine Line;
        Line.Level = Level;
        Line.Category = "Test";
        for (int32 Number = First; Number < First + Count; ++Number)
        {
            Line.Message = FString::Format("{}", Number);
            LOutputLogLibrary::AddLine(Data, Line);
        }
    }

    /** The messages of every row of Data */
    [[nodiscard]] static TArray<FString> GetAll(const FOutputLogData& Data)
    {
        TArray<FString> Messages;
        for (const FLogLine& Line : LOutputLogLibrary::GetLog(Data, 0, FOutputLogData::MaxLines).Lines)
        {
            Messages.Add(Line.Message);
        }
        return Messages;
    }
};

TEST_CASE("Output Log: a warning stays when many other lines follow")
{
    constexpr int32 Most = FOutputLogData::MaxLines;
    FOutputLogData Data;
    LTestLogLinesLibrary::Add(Data, ELogLevel::Info, 0, 10);
    LTestLogLinesLibrary::Add(Data, ELogLevel::Warning, 10, 1);
    LTestLogLinesLibrary::Add(Data, ELogLevel::Info, 11, Most * 3);
    const TArray<FString> Messages = LTestLogLinesLibrary::GetAll(Data);
    REQUIRE(Messages.Num() <= Most);
    REQUIRE(Messages.Num() > Most / 2);
    CHECK(Messages[0] == "10");

    // The newest of the others are kept, in order
    const int32 Offset = 11 + Most * 3 - Messages.Num();
    bool bInOrder = true;
    for (int32 Index = 1; Index < Messages.Num(); ++Index)
    {
        bInOrder = bInOrder && Messages[Index] == FString::Format("{}", Offset + Index);
    }
    CHECK(bInOrder);

    // With a filter, and without it again, the rows are those of the lines still kept
    LOutputLogLibrary::SetLevel(Data, 1);
    CHECK(LTestLogLinesLibrary::GetAll(Data) == TArray<FString>({"10"}));
    LTestLogLinesLibrary::Add(Data, ELogLevel::Info, 0, Most);
    CHECK(LTestLogLinesLibrary::GetAll(Data) == TArray<FString>({"10"}));
    LOutputLogLibrary::SetLevel(Data, 0);
    CHECK(LTestLogLinesLibrary::GetAll(Data).Num() == Data.Lines.Num());
}

TEST_CASE("Output Log: among warnings alone the oldest go first")
{
    constexpr int32 Most = FOutputLogData::MaxLines;
    FOutputLogData Data;
    LTestLogLinesLibrary::Add(Data, ELogLevel::Warning, 0, Most - 2);
    LTestLogLinesLibrary::Add(Data, ELogLevel::Info, Most - 2, 2);
    CHECK(LTestLogLinesLibrary::GetAll(Data).Num() == Most);
    LTestLogLinesLibrary::Add(Data, ELogLevel::Error, Most, 1);

    // A quarter is gone at once: the two other lines, and the oldest warnings
    const TArray<FString> Messages = LTestLogLinesLibrary::GetAll(Data);
    REQUIRE(Messages.Num() == Most - Most / 4 + 1);
    CHECK(Messages[0] == FString::Format("{}", Most / 4 - 2));
    CHECK(Messages[Messages.Num() - 2] == FString::Format("{}", Most - 3));
    CHECK(Messages[Messages.Num() - 1] == FString::Format("{}", Most));
}

TEST_CASE("Output Log: only the rows asked for are copied, and the taller ones that reach them or the end")
{
    FOutputLogData Data;
    LTestLogLinesLibrary::Add(Data, ELogLevel::Info, 0, 100);
    LTestLogLinesLibrary::Add(Data, ELogLevel::Warning, 100, 3);
    FLogLine Tall;
    Tall.Message = "Two\nlines 1";
    LOutputLogLibrary::AddLine(Data, Tall);

    FOutputLogView View = LOutputLogLibrary::GetLog(Data, 20, 3);
    CHECK(View.Shown == 104);
    CHECK(LOutputLogLibrary::GetCountText(Data) == "104 of 104 lines");
    CHECK(View.Rows == TArray<int32>({20, 21, 22, 103}));
    CHECK(View.Lines[0].Message == "20");
    CHECK(View.Lines[3].Message == Tall.Message);

    // The rows are those of the filter, also for a line that comes later
    LOutputLogLibrary::SetFilter(Data, "1");
    LTestLogLinesLibrary::Add(Data, ELogLevel::Info, 200, 2);
    View = LOutputLogLibrary::GetLog(Data, 1, 2);
    CHECK(View.Shown == 24);
    CHECK(LOutputLogLibrary::GetCountText(Data) == "24 of 106 lines");
    CHECK(View.Rows == TArray<int32>({1, 2}));
    CHECK(View.Lines[0].Message == "10");

    // The row above has a second line, which reaches into the first row asked for
    View = LOutputLogLibrary::GetLog(Data, 23, 50);
    CHECK(View.Rows == TArray<int32>({22, 23}));
    CHECK(View.Lines[1].Message == "201");

    // A place past the end, as when lines went since the last frame, has no rows
    View = LOutputLogLibrary::GetLog(Data, 500, 50);
    CHECK(View.Rows.IsEmpty());

    LOutputLogLibrary::Clear(Data);
    View = LOutputLogLibrary::GetLog(Data, 0, 50);
    CHECK(View.Rows.IsEmpty());
    CHECK(LOutputLogLibrary::GetCountText(Data) == "0 of 0 lines");
}
