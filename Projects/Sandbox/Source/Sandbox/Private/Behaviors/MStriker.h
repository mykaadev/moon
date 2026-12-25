#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// Strikes over whatever the character does when the player presses Slash, and makes those flinch whom the sword reaches
class MStriker final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

private: // Functions
    /** Hears the notifies of the clips: Strike is the moment in which the sword hits */
    void OnNotify(const FString& Name);

private: // Variables
    /** How far the sword reaches */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"))
    float Distance = 150.0f;

    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** Strikes */
    FInputActionId SlashAction;
};
