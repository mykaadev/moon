#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// Strikes when the player presses Slash: it fires that trigger of the entity's animation graph, which knows what a strike looks like
class MSlasher final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

private: // Variables
    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** Strikes */
    FInputActionId SlashAction;
};
