#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// Lets the player drive the Character on the same entity
class BPlayerControlBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnEnable() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End BBehavior

    /** The first Player Control of World that is on, or null */
    [[nodiscard]] static BPlayerControlBehavior* FindPlayer(class MWorld& World);

private: // Functions
    /** The first Player Control of World that is on and is not Ignored, or null */
    [[nodiscard]] static BPlayerControlBehavior* FindRunning(class MWorld& World, const BPlayerControlBehavior* Ignored);

private: // Variables
    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** The character it drives, on the same entity */
    class BCharacterBehavior* Character = nullptr;

    /** Walks */
    FInputActionId MoveAction;

    /** Held to run */
    FInputActionId RunAction;

    /** Jumps */
    FInputActionId JumpAction;
};