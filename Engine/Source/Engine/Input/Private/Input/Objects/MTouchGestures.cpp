#include "Input/Objects/MTouchGestures.h"

void MTouchGestures::Update(const FTouchInput& Input, FInputDeviceState& OutDevices)
{
    const auto SetInput = [&OutDevices](ETouchInput Which) { OutDevices.Touches[static_cast<int32>(Which)] = true; };
    OutDevices.Touches.Fill(false);
    OutDevices.TouchDrag = FVector2::Zero();
    bool bDragged = false;
    for (const FPointer& Pointer : Input.Pointers)
    {
        if (Pointer.Kind != EPointerKind::Finger || Pointer.bClaimed)
        {
            continue;
        }

        // Also for a finger that came and went in one frame
        SetInput(ETouchInput::Press);
        const FVector2 Way = Pointer.Position - Pointer.Start;
        const FFinger* const Known = Fingers.FindByPredicate([&Pointer](const FFinger& Finger) { return Finger.Pointer == Pointer.Id; });
        bool bDrags = Known != nullptr && Known->bDrags;
        FVector2 Moved = Pointer.Position - Pointer.LastPosition;
        if (Known == nullptr && Pointer.bMoved && !Pointer.bCanceled)
        {
            const bool bQuick = Input.bSwipes && Pointer.Seconds <= Input.Settings.SwipeSeconds;
            const bool bSwipes = bQuick && Way.Length() >= Input.Settings.SwipeDistance * Input.Scale;
            if (bSwipes)
            {
                SetInput(GetSwipe(Way));
            }

            // A drag that is sure late gives the whole way at once, so what follows the finger is under it
            bDrags = !bSwipes && (!bQuick || Pointer.bEnded);
            Moved = Way;
            if (bSwipes || bDrags)
            {
                Fingers.Add(FFinger(Pointer.Id, bDrags));
            }
        }
        else if (Known == nullptr && Pointer.bEnded && !Pointer.bCanceled && Pointer.Seconds <= Input.Settings.TapSeconds)
        {
            SetInput(ETouchInput::Tap);
        }

        // With two fingers that drag, the first one counts
        if (bDrags && !bDragged)
        {
            bDragged = true;
            OutDevices.TouchDrag = FVector2(Moved.X, -Moved.Y) / LMathLibrary::Max(Input.PictureHeight, 1.0f);
        }
    }
    Fingers.RemoveAll([&Input](const FFinger& Finger)
    {
        for (const FPointer& Pointer : Input.Pointers)
        {
            if (Pointer.Id == Finger.Pointer && !Pointer.bEnded)
            {
                return false;
            }
        }
        return true;
    });
}

ETouchInput MTouchGestures::GetSwipe(FVector2 Way)
{
    if (LMathLibrary::Abs(Way.X) > LMathLibrary::Abs(Way.Y))
    {
        return Way.X > 0.0f ? ETouchInput::SwipeRight : ETouchInput::SwipeLeft;
    }
    return Way.Y > 0.0f ? ETouchInput::SwipeDown : ETouchInput::SwipeUp;
}
