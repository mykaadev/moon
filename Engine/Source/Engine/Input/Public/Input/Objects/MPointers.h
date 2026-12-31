#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/FPointer.h"

// The mouse buttons and the fingers that are down. Each belongs to the first thing that wants it as it goes down, or else to the game
class MPointers final
{
public: // Functions
    /** Nothing is down */
    MPointers() = default;

    /** Lets go of its owners */
    ~MPointers();

    MPointers(const MPointers&) = delete;
    MPointers& operator=(const MPointers&) = delete;

    /** Asks Owner about the presses of the next frame, before all that offered themselves earlier in this one */
    void Offer(class MPointerOwner& Owner);

    /** Starts a frame: what was offered in the last one is asked now. Presses that ended are gone, and so are those of owners that are not there anymore */
    void BeginFrame();

    /** A press goes down at Position, in window points. True when it is the game's, false when something else claimed it */
    bool Begin(EPointerKind Kind, uint64 Device, FVector2 Position);

    /** The press is at Position now. TapDistance is how far it may go and still be a tap, in points */
    void Move(EPointerKind Kind, uint64 Device, FVector2 Position, float TapDistance);

    /** The press goes up; it does not count when bCanceled */
    void End(EPointerKind Kind, uint64 Device, bool bCanceled = false);

    /** Ends each press without counting it */
    void CancelAll();

    /** Tells the owners about their presses, DeltaTime seconds after the last time */
    void Update(float DeltaTime);

    /** True when something on the screen has a turn of the mouse wheel at Position */
    [[nodiscard]] bool ClaimWheel(FVector2 Position) const;

    /** The presses, in the order that they went down; also those that end in this frame */
    [[nodiscard]] const TArray<FPointer>& GetAll() const { return Pointers; }

private: // Functions
    // An owner that ends takes itself out
    friend class MPointerOwner;

    /** Takes Owner out of the lists; its presses belong to nothing */
    void Forget(const class MPointerOwner& Owner);

    /** Tells the owner of the press at Index that it ends */
    void Release(int32 Index);

    /** The press that is down now, or null */
    [[nodiscard]] FPointer* Find(EPointerKind Kind, uint64 Device);

private: // Variables
    /** The presses */
    TArray<FPointer> Pointers;

    /** What was drawn in the last frame, what lies on top last */
    TArray<class MPointerOwner*> Asked;

    /** What was drawn in this frame, what lies on top last */
    TArray<class MPointerOwner*> Offered;

    /** The number of the next press */
    uint32 NextId = 1;
};
