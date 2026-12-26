#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Templates/Types/TFunction.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/TSharedPtr.h"
#include "Core/Templates/Types/TUniquePtr.h"
#include "Core/Templates/Types/TypeHash.h"
#include "TestHelpers.h"

#include <cstring>

TEST_CASE("TOptional holds a value or nothing")
{
    TOptional<int32> Empty;
    CHECK_FALSE(Empty.IsSet());
    CHECK(Empty.Get(5) == 5);

    TOptional<int32> Value = 3;
    CHECK(Value.IsSet());
    CHECK(Value.GetValue() == 3);
    CHECK(Value == 3);
    CHECK(*Value == 3);

    Value.Reset();
    CHECK(Value == Empty);

    TOptional<FString> Name;
    Name.Emplace("Alice");
    CHECK(Name->Len() == 5);
}

// A base class for the pointer tests
class FShape
{
public: // Functions
    /** Destroys the shape */
    virtual ~FShape() = default;

    /** Number of corners */
    [[nodiscard]] virtual int32 GetCorners() const = 0;
};

// A shape that counts its destruction
class FSquare final : public FShape
{
public: // Functions
    /** Constructor */
    explicit FSquare(int32* InDestroyedCount)
        : DestroyedCount(InDestroyedCount)
    {
    }

    /** Adds one to the destruction counter */
    ~FSquare() override { ++*DestroyedCount; }

    //~ Begin FShape
    [[nodiscard]] int32 GetCorners() const override { return 4; }
    //~ End FShape

private: // Variables
    /** Incremented when the square is destroyed. The test that creates the square owns it */
    int32* DestroyedCount = nullptr;
};

TEST_CASE("TUniquePtr owns, moves and destroys")
{
    int32 Destroyed = 0;
    {
        TUniquePtr<FShape> Shape = MakeUnique<FSquare>(&Destroyed);
        CHECK(Shape.IsValid());
        CHECK(Shape->GetCorners() == 4);

        TUniquePtr<FShape> NewOwner = MoveTemp(Shape);
        CHECK_FALSE(Shape.IsValid());
        CHECK(Shape == nullptr);
        CHECK(NewOwner.IsValid());
        CHECK(Destroyed == 0);
    }
    CHECK(Destroyed == 1);

    TUniquePtr<FShape> Reset = MakeUnique<FSquare>(&Destroyed);
    Reset.Reset();
    CHECK(Destroyed == 2);
}

TEST_CASE("TSharedPtr shares ownership; TWeakPtr observes")
{
    int32 Destroyed = 0;
    TWeakPtr<FShape> Observer;
    {
        TSharedPtr<FShape> First = MakeShared<FSquare>(&Destroyed);
        Observer = First;
        {
            const TSharedPtr<FShape> Second = First;
            CHECK(First.GetOwnerCount() == 2);
        }
        CHECK(First.GetOwnerCount() == 1);
        CHECK(Observer.IsValid());
        CHECK(Observer.Pin()->GetCorners() == 4);
    }
    CHECK(Destroyed == 1);
    CHECK_FALSE(Observer.IsValid());
    CHECK_FALSE(Observer.Pin().IsValid());
}

TEST_CASE("TFunction stores any matching callable")
{
    TFunction<int32(int32, int32)> Operation;
    CHECK_FALSE(Operation.IsSet());

    Operation = [](int32 A, int32 B)
    {
        return A + B;
    };
    CHECK(Operation(2, 3) == 5);

    int32 Calls = 0;
    TFunction<void()> Counter = [&Calls]()
    {
        ++Calls;
    };
    Counter();
    Counter();
    CHECK(Calls == 2);

    Counter.Reset();
    CHECK_FALSE(Counter.IsSet());
}

TEST_CASE("LHashLibrary::Bytes gives the well-known 64-bit hash's values, and another hash for changed bytes or seeds")
{
    const auto Hash = [](const char* Text, uint64 Seed = 0)
    {
        return LHashLibrary::Bytes(Seed, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Text), static_cast<int32>(std::strlen(Text))));
    };

    // Published values, so other tools can check a hash
    CHECK(Hash("") == 0xEF46DB3751D8E999ull);
    CHECK(Hash("abc") == 0x44BC2CF5AD770999ull);
    CHECK(Hash("The quick brown fox jumps over the lazy dog, again and again.") == 0x0D5855A4D152A2D5ull);

    CHECK(Hash("The quick brown fox jumps over the lazy dog, again and again!") != Hash("The quick brown fox jumps over the lazy dog, again and again."));
    CHECK(Hash("a", 1) != Hash("a", 2));
}
