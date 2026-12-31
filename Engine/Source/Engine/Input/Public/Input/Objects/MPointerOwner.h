#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/FPointer.h"

// Something on the screen that presses can belong to, such as a screen of the game. It offers itself to the pointers in each frame that it is
// drawn; what is drawn later lies over it and is asked first
class MPointerOwner
{
public: // Functions
    /** No press belongs to it */
    MPointerOwner() = default;

    /** Lets go of its presses, which then belong to nothing */
    virtual ~MPointerOwner();

    MPointerOwner(const MPointerOwner&) = delete;
    MPointerOwner& operator=(const MPointerOwner&) = delete;

    /** True to have Pointer, which just went down, until it goes up. Nothing else sees it then */
    [[nodiscard]] virtual bool ClaimPointer(const FPointer& Pointer) = 0;

    /** Runs in each frame that its Pointer is down, before the actions are read */
    virtual void HoldPointer([[maybe_unused]] const FPointer& Pointer) {}

    /** Runs once when its Pointer goes up, after the last HoldPointer; it does not count when bCanceled */
    virtual void ReleasePointer([[maybe_unused]] const FPointer& Pointer) {}

    /** True to have a turn of the mouse wheel at Position, in window points */
    [[nodiscard]] virtual bool ClaimWheel([[maybe_unused]] FVector2 Position) { return false; }

private: // Variables
    // The pointers keep it here while they know it
    friend class MPointers;

    /** The pointers that it was offered to; null before the first time */
    class MPointers* Pointers = nullptr;
};
