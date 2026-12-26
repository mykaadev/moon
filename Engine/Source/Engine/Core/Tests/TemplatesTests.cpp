#include "Core/Templates/Types/TSharedPtr.h"
#include "TestHelpers.h"

#include <cstring>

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
