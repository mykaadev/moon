#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// A camera that flies free, to look around a scene or take pictures. While it runs on the
// viewed camera, the player's free camera actions fly it where it looks and turn it, starting
// from where the camera is; without input it leaves the camera alone. It moves the camera's own
// place, so it is meant for a camera without a parent. The game's .input file declares the
// FreeCamera context with four actions: FreeCameraMove (Axis2D, X right and Y forward),
// FreeCameraLift (Axis1D, up), FreeCameraLook (Axis2D, X right and Y up) and FreeCameraFast
// (held to fly faster). On a camera in a prefab or a scene:
//
//     [Components.FreeCamera]
//     FlySpeed = 900.0
//
// The FreeCamera context is on while the viewed camera's free camera runs, and goes off when
// that one is switched off
class MFreeCamera final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End MBehavior

private:
    /** True when the input and all four actions were found */
    [[nodiscard]] bool HasActions() const;

    /** True while its entity is the camera the world is seen through */
    [[nodiscard]] bool IsViewed() const;

private: // Variables
    /** The input context that holds the actions */
    static constexpr FStringView ContextName = "FreeCamera";

    /** Flying speed, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FlySpeed = 900.0f;

    /** How many times faster it flies while FreeCameraFast is held */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FastMultiplier = 5.0f;

    /** How fast it turns at full look, in degrees per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float TurnRate = 80.0f;

    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** Flies along the ground: X right, Y forward */
    FInputActionId MoveAction;

    /** Flies straight up or down */
    FInputActionId LiftAction;

    /** Turns: X right, Y up */
    FInputActionId LookAction;

    /** Held to fly faster */
    FInputActionId FastAction;
};
