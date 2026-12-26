#pragma once

#include "Audio/Types/AudioTypes.h"
#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// The seat of something the player can use, such as a cart or rocket
class BSeatBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End BBehavior

    /** Puts Player in the seat: its entity goes off, and the camera of the seat goes on */
    void Enter(FEntity Player);

    /** Puts the driver beside the seat again */
    void Leave();

    /** Keeps the driver in while bInLocked, such as high above the ground */
    void SetLocked(bool bInLocked) { bLocked = bInLocked; }

    /** Shows Text to the driver from now on, in place of Ride Hint */
    void SetRideHint(FStringView Text) { RideHint = FString(Text); }

    /** True while someone sits in it */
    [[nodiscard]] bool HasDriver() const { return Driver.IsValid(); }

private: // Functions
    /** The player when it is near enough to get in, or an invalid handle */
    [[nodiscard]] FEntity FindNearPlayer() const;

    /** Shows Text on the screen instead of the last one; empty for none */
    void ShowHint(FStringView Text);

    /** Switches the camera of the seat on or off. The view keeps its direction */
    void UseCamera(bool bUse) const;

private: // Variables
    /** How near the player must be to get in, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float EnterDistance = 300.0f;

    /** How far to the left the driver gets out, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float ExitDistance = 220.0f;

    /** Shows on the screen while the player is near */
    MPROPERTY(EditAnywhere)
    FString EnterHint = "Press E to get in.";

    /** Shows on the screen while someone sits in it */
    MPROPERTY(EditAnywhere)
    FString RideHint = "Press E to get out.";

    /** Plays while someone sits in it */
    MPROPERTY(EditAnywhere)
    FSoundCue EngineSound;

    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** Plays the sound of the engine; null in a world without sounds */
    class SSoundPlayerSubsystem* Sounds = nullptr;

    /** Gets in and out */
    FInputActionId UseAction;

    /** The player in the seat; invalid for none */
    FEntity Driver;

    /** The child with the camera; invalid for none */
    FEntity Camera;

    /** The hint that it shows now; empty for none */
    FString Hint;

    /** The sound of the engine while it plays */
    FSoundHandle EngineLoop;

    /** True when the driver cannot get out */
    bool bLocked = false;

    /** True when the player was near in the last frame */
    bool bWasNear = false;
};
