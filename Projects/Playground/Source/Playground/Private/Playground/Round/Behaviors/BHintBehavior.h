#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Shows a text on the screen while the player is near
class BHintBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    //~ End BBehavior

private: // Functions
    /** Shows the text when the player comes in */
    void OnTouchBegin(const struct FTouch3D& Touch);

    /** Hides the text when the player leaves */
    void OnTouchEnd(FEntity Other);

private: // Variables
    /** What to tell the player */
    MPROPERTY(EditAnywhere, Tooltip("What to tell the player"))
    FString Text;
};
