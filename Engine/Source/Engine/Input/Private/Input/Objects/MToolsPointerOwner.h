#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Objects/MPointerOwner.h"

// Gives the UI of the tools the presses on its panels, and its mouse to the first finger on them
class MToolsPointerOwner final : public MPointerOwner
{
public: // Functions
    [[nodiscard]] bool ClaimPointer(const FPointer& Pointer) override;
    void HoldPointer(const FPointer& Pointer) override;
    void ReleasePointer(const FPointer& Pointer) override;
    [[nodiscard]] bool ClaimWheel(FVector2 Position) override;

private: // Variables
    /** The press of the finger that is the mouse; 0 for none */
    uint32 Finger = 0;
};
