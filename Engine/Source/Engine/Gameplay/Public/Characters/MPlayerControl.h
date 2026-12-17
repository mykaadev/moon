#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// Lets the player drive the Character on the same entity
class MPlayerControl final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnEnable() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End MBehavior

    /** The first Player Control of World that is on, or null */
    [[nodiscard]] static MPlayerControl* FindPlayer(class MWorld& World);

private: // Functions
    /** The first Player Control of World that is on and is not Ignored, or null */
    [[nodiscard]] static MPlayerControl* FindRunning(class MWorld& World, const MPlayerControl* Ignored);

private: // Variables
    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** The character it drives, on the same entity */
    class MCharacter* Character = nullptr;

    /** Walks */
    FInputActionId MoveAction;

    /** Held to run */
    FInputActionId RunAction;

    /** Jumps */
    FInputActionId JumpAction;
};