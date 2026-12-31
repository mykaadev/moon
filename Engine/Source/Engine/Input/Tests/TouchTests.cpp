#include "Input/Objects/MPointerOwner.h"
#include "Input/Objects/MPointers.h"
#include "Input/Objects/MTouchGestures.h"

#include <doctest/doctest.h>

// Something on the screen that has all presses left of Right
class MTestPointerOwner final : public MPointerOwner
{
public: // Functions
    /** Constructor */
    explicit MTestPointerOwner(float InRight) : Right(InRight) {}

    [[nodiscard]] bool ClaimPointer(const FPointer& Pointer) override { return Pointer.Start.X < Right; }
    void HoldPointer(const FPointer& Pointer) override { Held = Pointer.Position; }
    void ReleasePointer(const FPointer& Pointer) override { (Pointer.bCanceled ? Canceled : Released) += 1; }

public: // Variables
    /** Where its part of the screen ends */
    float Right = 0.0f;

    /** Where its press was last */
    FVector2 Held;

    /** How many presses went up */
    int32 Released = 0;

    /** How many ended without counting */
    int32 Canceled = 0;
};

// Fingers on a picture of 1000 points, in frames of a tenth of a second
class MTouchTest final
{
public: // Functions
    /** Ends the frame, and gives what the fingers did in it */
    FInputDeviceState EndFrame(bool bSwipes = true)
    {
        FInputDeviceState Devices;
        Pointers.Update(0.1f);
        Gestures.Update(FTouchInput(Pointers.GetAll(), Settings, 1.0f, 1000.0f, bSwipes), Devices);
        Pointers.BeginFrame();
        return Devices;
    }

    /** Moves the finger Finger to Position */
    void Move(uint64 Finger, FVector2 Position) { Pointers.Move(EPointerKind::Finger, Finger, Position, Settings.TapDistance); }

    /** True when Input is on in Devices */
    [[nodiscard]] static bool Has(const FInputDeviceState& Devices, ETouchInput Input) { return Devices.Read(FInputSource::FromTouch(Input)).X > 0.0f; }

public: // Variables
    /** The usual times and distances */
    FTouchSettings Settings;

    /** The fingers */
    MPointers Pointers;

    /** What they do */
    MTouchGestures Gestures;
};

TEST_CASE("Touch - a press belongs to what lies on top, until it goes up or its owner is gone")
{
    MPointers Pointers;
    MTestPointerOwner Below(500.0f);
    TUniquePtr<MTestPointerOwner> Above = MakeUnique<MTestPointerOwner>(100.0f);
    const auto BeginFrame = [&]()
    {
        Pointers.Offer(Below);
        if (Above.IsValid())
        {
            Pointers.Offer(*Above);
        }
        Pointers.BeginFrame();
    };
    BeginFrame();
    CHECK_FALSE(Pointers.Begin(EPointerKind::Finger, 1, FVector2(50.0f, 0.0f)));
    CHECK_FALSE(Pointers.Begin(EPointerKind::Finger, 2, FVector2(300.0f, 0.0f)));
    CHECK(Pointers.Begin(EPointerKind::Mouse, 1, FVector2(800.0f, 0.0f)));

    // The first finger goes over to the game's part, and still belongs to what it went down on
    Pointers.Move(EPointerKind::Finger, 1, FVector2(900.0f, 0.0f), 12.0f);
    Pointers.Update(0.1f);
    CHECK(Above->Held.X == 900.0f);
    CHECK(Below.Held.X == 300.0f);
    Pointers.End(EPointerKind::Finger, 1);
    Pointers.Update(0.1f);
    CHECK(Above->Released == 1);
    CHECK(Below.Released == 0);

    // One that ends, or that does not show anymore, loses its presses, which do not become the game's
    BeginFrame();
    CHECK_FALSE(Pointers.Begin(EPointerKind::Finger, 3, FVector2(50.0f, 0.0f)));
    Above.Reset();
    Pointers.BeginFrame();
    CHECK(Below.Canceled == 1);
    REQUIRE(Pointers.GetAll().Num() == 3);
    CHECK(Pointers.GetAll()[2].bClaimed);
    CHECK(Pointers.GetAll()[2].Owner == nullptr);
}

TEST_CASE("Touch - each finger does one of tap, swipe and drag")
{
    MTouchTest Test;

    // Down and up in one frame is a tap, and a finger that stays is none
    Test.Pointers.Begin(EPointerKind::Finger, 1, FVector2(100.0f, 100.0f));
    Test.Pointers.End(EPointerKind::Finger, 1);
    FInputDeviceState Devices = Test.EndFrame();
    CHECK(MTouchTest::Has(Devices, ETouchInput::Tap));
    CHECK(MTouchTest::Has(Devices, ETouchInput::Press));
    Test.Pointers.Begin(EPointerKind::Finger, 1, FVector2(100.0f, 100.0f));
    for (int32 Frame = 0; Frame < 4; ++Frame)
    {
        CHECK(MTouchTest::Has(Test.EndFrame(), ETouchInput::Press));
    }
    Test.Pointers.End(EPointerKind::Finger, 1);
    CHECK_FALSE(MTouchTest::Has(Test.EndFrame(), ETouchInput::Tap));
    CHECK_FALSE(MTouchTest::Has(Test.EndFrame(), ETouchInput::Press));

    // A quick way is one swipe, as soon as it is long enough, and no drag after it
    Test.Pointers.Begin(EPointerKind::Finger, 1, FVector2(100.0f, 100.0f));
    Test.Move(1, FVector2(110.0f, 160.0f));
    Devices = Test.EndFrame();
    CHECK(MTouchTest::Has(Devices, ETouchInput::SwipeDown));
    Test.Move(1, FVector2(110.0f, 400.0f));
    Devices = Test.EndFrame();
    CHECK_FALSE(MTouchTest::Has(Devices, ETouchInput::SwipeDown));
    CHECK(Devices.TouchDrag == FVector2::Zero());
    Test.Pointers.End(EPointerKind::Finger, 1);
    CHECK_FALSE(MTouchTest::Has(Test.EndFrame(), ETouchInput::Tap));

    // A slow way is a drag, which has all of the way in the end; up is positive
    Test.Pointers.Begin(EPointerKind::Finger, 1, FVector2(100.0f, 500.0f));
    FVector2 Dragged;
    for (int32 Step = 1; Step <= 5; ++Step)
    {
        Test.Move(1, FVector2(100.0f, 500.0f - 20.0f * static_cast<float>(Step)));
        Dragged += Test.EndFrame().TouchDrag;
    }
    CHECK(Dragged.Equals(FVector2(0.0f, 0.1f)));
    Test.Pointers.End(EPointerKind::Finger, 1);
    static_cast<void>(Test.EndFrame());

    // Where no action reads swipes, a drag starts at once
    Test.Pointers.Begin(EPointerKind::Finger, 1, FVector2(100.0f, 500.0f));
    Test.Move(1, FVector2(200.0f, 500.0f));
    CHECK(Test.EndFrame(false).TouchDrag.Equals(FVector2(0.1f, 0.0f)));
}
