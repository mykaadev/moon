#include "Developer/OutputLog/Library/FOutputLog.h"

#include <doctest/doctest.h>

// Log lines for a test, each with its number as the message
class FTestLogLines final
{
public: // Functions
    FTestLogLines() = delete;

    /** Adds Count lines of Level to Data, numbered from First on */
    static void Add(FOutputLogData& Data, ELogLevel Level, int32 First, int32 Count)
    {
        FLogLine Line;
        Line.Level = Level;
        Line.Category = "Test";
        for (int32 Number = First; Number < First + Count; ++Number)
        {
            Line.Message = FString::Format("{}", Number);
            FOutputLog::AddLine(Data, Line);
        }
    }

    /** The messages of every row of Data */
    [[nodiscard]] static TArray<FString> GetAll(const FOutputLogData& Data)
    {
        TArray<FString> Messages;
        for (const FLogLine& Line : FOutputLog::GetLog(Data, 0, FOutputLogData::MaxLines).Lines)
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
    FTestLogLines::Add(Data, ELogLevel::Info, 0, 10);
    FTestLogLines::Add(Data, ELogLevel::Warning, 10, 1);
    FTestLogLines::Add(Data, ELogLevel::Info, 11, Most * 3);
    const TArray<FString> Messages = FTestLogLines::GetAll(Data);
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
    FOutputLog::SetLevel(Data, 1);
    CHECK(FTestLogLines::GetAll(Data) == TArray<FString>({"10"}));
    FTestLogLines::Add(Data, ELogLevel::Info, 0, Most);
    CHECK(FTestLogLines::GetAll(Data) == TArray<FString>({"10"}));
    FOutputLog::SetLevel(Data, 0);
    CHECK(FTestLogLines::GetAll(Data).Num() == Data.Lines.Num());
}

TEST_CASE("Output Log: among warnings alone the oldest go first")
{
    constexpr int32 Most = FOutputLogData::MaxLines;
    FOutputLogData Data;
    FTestLogLines::Add(Data, ELogLevel::Warning, 0, Most - 2);
    FTestLogLines::Add(Data, ELogLevel::Info, Most - 2, 2);
    CHECK(FTestLogLines::GetAll(Data).Num() == Most);
    FTestLogLines::Add(Data, ELogLevel::Error, Most, 1);

    // A quarter is gone at once: the two other lines, and the oldest warnings
    const TArray<FString> Messages = FTestLogLines::GetAll(Data);
    REQUIRE(Messages.Num() == Most - Most / 4 + 1);
    CHECK(Messages[0] == FString::Format("{}", Most / 4 - 2));
    CHECK(Messages[Messages.Num() - 2] == FString::Format("{}", Most - 3));
    CHECK(Messages[Messages.Num() - 1] == FString::Format("{}", Most));
}

TEST_CASE("Output Log: only the rows asked for are copied, and the taller ones that reach them or the end")
{
    FOutputLogData Data;
    FTestLogLines::Add(Data, ELogLevel::Info, 0, 100);
    FTestLogLines::Add(Data, ELogLevel::Warning, 100, 3);
    FLogLine Tall;
    Tall.Message = "Two\nlines 1";
    FOutputLog::AddLine(Data, Tall);

    FOutputLogView View = FOutputLog::GetLog(Data, 20, 3);
    CHECK(View.Shown == 104);
    CHECK(FOutputLog::GetCountText(Data) == "104 of 104 lines");
    CHECK(View.Rows == TArray<int32>({20, 21, 22, 103}));
    CHECK(View.Lines[0].Message == "20");
    CHECK(View.Lines[3].Message == Tall.Message);

    // The rows are those of the filter, also for a line that comes later
    FOutputLog::SetFilter(Data, "1");
    FTestLogLines::Add(Data, ELogLevel::Info, 200, 2);
    View = FOutputLog::GetLog(Data, 1, 2);
    CHECK(View.Shown == 24);
    CHECK(FOutputLog::GetCountText(Data) == "24 of 106 lines");
    CHECK(View.Rows == TArray<int32>({1, 2}));
    CHECK(View.Lines[0].Message == "10");

    // The row above has a second line, which reaches into the first row asked for
    View = FOutputLog::GetLog(Data, 23, 50);
    CHECK(View.Rows == TArray<int32>({22, 23}));
    CHECK(View.Lines[1].Message == "201");

    // A place past the end, as when lines went since the last frame, has no rows
    View = FOutputLog::GetLog(Data, 500, 50);
    CHECK(View.Rows.IsEmpty());

    FOutputLog::Clear(Data);
    View = FOutputLog::GetLog(Data, 0, 50);
    CHECK(View.Rows.IsEmpty());
    CHECK(FOutputLog::GetCountText(Data) == "0 of 0 lines");
}
