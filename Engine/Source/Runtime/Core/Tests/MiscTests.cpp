#include "Misc/FGuid.h"
#include "Misc/TResult.h"
#include "Templates/TUniquePtr.h"
#include "TestHelpers.h"

/** Text as a positive number, or an error that says why it is not one */
static TResult<int32> ParsePositive(FStringView Text)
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
static TResult<void> RequireEven(int32 Number)
{
    if (Number % 2 != 0)
    {
        return MakeError("{} is odd.", Number);
    }
    return {};
}

TEST_CASE("TResult carries a value or an error")
{
    const TResult<int32> Good = ParsePositive("12");
    CHECK(Good.IsOk());
    CHECK(Good.GetValue() == 12);

    const TResult<int32> NotNumber = ParsePositive("abc");
    CHECK(NotNumber.IsError());
    CHECK(NotNumber.GetError().Message == "'abc' is not a number.");

    CHECK(ParsePositive("-3").GetError().Message == "-3 is not positive.");

    CHECK(RequireEven(4).IsOk());
    CHECK(RequireEven(3).GetError().Message == "3 is odd.");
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
}
