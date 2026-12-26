#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// Strikes when the player presses Slash: it fires that trigger of the entity's animation graph, which knows what a strike looks like
class BSlasherBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    //~ End BBehavior

private: // Variables
    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** Strikes */
    FInputActionId SlashAction;
};
