#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// Lets the player drive the Character on the same entity: forward is where the viewed camera looks. The
// project's input actions need a Play context with Move (Axis2D), and may have Run and Jump (Bool). The
// context is on while a Player Control runs, so switching this off, such as for a menu, stops the
// character and the Follow Camera together:
//
//     if (MPlayerControl* const Player = MPlayerControl::FindPlayer(GetWorld()))
//     {
//         Player->SetEnabled(false);
//     }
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