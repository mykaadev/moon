#include "Core/Misc/Types/TResult.h"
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

#if defined(_WIN32)
#endif
