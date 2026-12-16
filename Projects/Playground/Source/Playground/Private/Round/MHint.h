#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Shows a text on the screen while the player is near. Put it on an entity with a Collider 3D that is a sensor
class MHint final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    //~ End MBehavior

private: // Functions
    /** Shows the text when the player comes in */
    void OnTouchBegin(const struct FTouch3D& Touch);

    /** Hides the text when the player leaves */
    void OnTouchEnd(MEntity Other);

private: // Variables
    /** What to tell the player */
    MPROPERTY(EditAnywhere, Tooltip("What to tell the player"))
    FString Text{};
};
