#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// Strikes over whatever the character does when the player presses Slash, and makes those flinch whom the sword reaches
class BStrikerBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    //~ End BBehavior

private: // Functions
    /** Hears the notifies of the clips: Strike is the moment in which the sword hits */
    void OnNotify(const FString& Name);

private: // Variables
    /** How far the sword reaches */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"))
    float Distance = 150.0f;

    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** Strikes */
    FInputActionId SlashAction;
};
