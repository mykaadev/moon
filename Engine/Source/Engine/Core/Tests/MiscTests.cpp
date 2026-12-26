#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Misc/Types/TResult.h"
#include "Core/Strings/Libraries/LWideTextLibrary.h"
#include "Core/Templates/Types/TUniquePtr.h"
#include "TestHelpers.h"

// Helpers for the tests in this file
class LMiscTestLibrary final
{
public: // Functions
    LMiscTestLibrary() = delete;

    /** Text as a positive number, or an error that says why it is not one */
    [[nodiscard]] static TResult<int32> ParsePositive(FStringView Text)
    {
        const TOptional<int64> Number = Text.ToInt64();
        if (!Number.IsSet())
        {
            return MakeError("'{}' is not a number.", Text);
        }
        if (Number.GetValue() <= 0)
        {
            return MakeError("{} is not positive.", Number.GetValue());
        }
        return static_cast<int32>(Number.GetValue());
    }

    /** Succeeds for an even Number */
    [[nodiscard]] static TResult<void> RequireEven(int32 Number)
    {
        if (Number % 2 != 0)
        {
            return MakeError("{} is odd.", Number);
        }
        return {};
    }

    /** Text as an even positive number doubled, passing the first error up */
    [[nodiscard]] static TResult<int32> DoubleEven(FStringView Text)
    {
        const TResult<int32> Number = ParsePositive(Text);
        ENGINE_RETURN_IF_ERROR(Number);
        ENGINE_RETURN_IF_ERROR(RequireEven(*Number));
        return *Number * 2;
    }
};

TEST_CASE("TResult carries a value or an error")
{
    const TResult<int32> Good = LMiscTestLibrary::ParsePositive("12");
    CHECK(Good.IsOk());
    CHECK(Good.GetValue() == 12);

    const TResult<int32> NotNumber = LMiscTestLibrary::ParsePositive("abc");
    CHECK(NotNumber.IsError());
    CHECK(NotNumber.GetError().Message == "'abc' is not a number.");

    CHECK(LMiscTestLibrary::ParsePositive("-3").GetError().Message == "-3 is not positive.");

    CHECK(LMiscTestLibrary::RequireEven(4).IsOk());
    CHECK(LMiscTestLibrary::RequireEven(3).GetError().Message == "3 is odd.");
}

TEST_CASE("ENGINE_RETURN_IF_ERROR passes the first error up")
{
    CHECK(LMiscTestLibrary::DoubleEven("8").GetValue() == 16);
    CHECK(LMiscTestLibrary::DoubleEven("abc").GetError().Message == "'abc' is not a number.");
    CHECK(LMiscTestLibrary::DoubleEven("7").GetError().Message == "7 is odd.");
}

TEST_CASE("TResult moves values out and converts derived pointers")
{
    // A base type for the conversion
    struct FBase
    {
        /** Destroys the object */
        virtual ~FBase() = default;
    };

    // A type that converts to its base
    struct FDerived final : FBase
    {
    };

    TResult<TUniquePtr<FBase>> Created = MakeUnique<FDerived>();
    REQUIRE(Created.IsOk());
    const TUniquePtr<FBase> Taken = Created.StealValue();
    CHECK(Taken.IsValid());
}

TEST_CASE("FGuid creates, prints and parses identifiers")
{
    const FGuid First = FGuid::NewGuid();
    const FGuid Second = FGuid::NewGuid();
    CHECK(First.IsValid());
    CHECK(First != Second);
    CHECK_FALSE(FGuid().IsValid());

    const FString Text = First.ToString();
    CHECK(Text.Len() == 36);
    CHECK(Text[14] == '4'); // version 4

    const TOptional<FGuid> Parsed = FGuid::Parse(Text);
    REQUIRE(Parsed.IsSet());
    CHECK(Parsed.GetValue() == First);

    const TOptional<FGuid> Known = FGuid::Parse("D477AB66-4A2A-49ED-8311-C837CBDAE3E1");
    REQUIRE(Known.IsSet());
    CHECK(Known->ToString() == "d477ab66-4a2a-49ed-8311-c837cbdae3e1");

    CHECK_FALSE(FGuid::Parse("not-a-guid").IsSet());
    CHECK_FALSE(FGuid::Parse("d477ab66-4a2a-49ed-8311-c837cbdae3eZ").IsSet());
    CHECK_FALSE(FGuid::Parse("d477ab66-4a2a-49ed-8311-c837cbda-3e1").IsSet()); // a dash out of place
    CHECK(FString::Format("{}", First) == Text);

    // From a hash: the same hash gives the same identifier, and even a hash of 0 gives a valid one
    CHECK(FGuid::FromHash(42) == FGuid::FromHash(42));
    CHECK(FGuid::FromHash(42) != FGuid::FromHash(43));
    CHECK(FGuid::FromHash(0).IsValid());
}

#if defined(_WIN32)
TEST_CASE("LSystemLibrary gives an environment value with every letter")
{
    _wputenv_s(L"MOON_TEST_FOLDER", L"C:/Users/Jos\u00E9/\u0416\u20AC");
    const FString Value = LSystemLibrary::GetEnvironmentValue("MOON_TEST_FOLDER");
    _wputenv_s(L"MOON_TEST_FOLDER", L"");
    CHECK(Value == "C:/Users/Jos\xC3\xA9/\xD0\x96\xE2\x82\xAC");
    CHECK(LSystemLibrary::GetEnvironmentValue("MOON_TEST_FOLDER").IsEmpty());
}

TEST_CASE("LWideTextLibrary keeps text the same on the way to Windows and back")
{
    // Letters of one to four bytes in UTF-8, the last of which takes two parts in UTF-16
    const FString Text = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x8C\x99";
    CHECK(LWideTextLibrary::FromUtf8(Text) == L"a\u00E9\u20AC\U0001F319");
    CHECK(LWideTextLibrary::ToUtf8(LWideTextLibrary::FromUtf8(Text)) == Text);
    CHECK(LWideTextLibrary::FromUtf8("").empty());
    CHECK(LWideTextLibrary::ToUtf8(L"").IsEmpty());
}
#endif

TEST_CASE("LSystemLibrary reads the clocks, the calendar and the environment")
{
    const uint64 Before = LSystemLibrary::GetMonotonicNanoseconds();
    LSystemLibrary::Sleep(0.001);
    CHECK(LSystemLibrary::GetMonotonicNanoseconds() > Before);
    CHECK(LSystemLibrary::GetUnixSeconds() > 1700000000);
    CHECK(LSystemLibrary::GetLogicalCoreCount() >= 1);
    CHECK(LSystemLibrary::GetCurrentThreadId() == LSystemLibrary::GetCurrentThreadId());
    CHECK(LSystemLibrary::GetEnvironmentValue("MOON_SURELY_NOT_SET_ANYWHERE").IsEmpty());

    // Three days later is three calendar days later
    const int64 Now = 1767268800; // 2026-01-01 at noon UTC, far from any daylight-saving change
    CHECK(LSystemLibrary::ToLocalTime(Now + 86400 * 3).DayNumber - LSystemLibrary::ToLocalTime(Now).DayNumber == 3);
    const FLocalTime Local = LSystemLibrary::ToLocalTime(Now);
    CHECK(Local.Month >= 1);
    CHECK(Local.Month <= 12);

    // A file stamp is "YYYY-MM-DD hh-mm-ss"
    const FString Stamp = LSystemLibrary::GetLocalFileStamp();
    CHECK(Stamp.Len() == 19);
    CHECK(Stamp[10] == ' ');
}

TEST_CASE("LMemoryLibrary copies and compares bytes")
{
    const uint8 Source[4] = {1, 2, 3, 4};
    uint8 Destination[4] = {};
    LMemoryLibrary::Copy(Destination, Source, sizeof(Source));
    CHECK(LMemoryLibrary::Compare(Destination, Source, sizeof(Source)) == 0);
    Destination[3] = 9;
    CHECK(LMemoryLibrary::Compare(Destination, Source, sizeof(Source)) > 0);
}
