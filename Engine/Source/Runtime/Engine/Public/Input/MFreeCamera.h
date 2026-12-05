#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "World/MBehavior.h"

// A camera that flies free, to look around a scene or take pictures. While it runs, the
// player's free camera actions fly it where it looks and turn it, starting from where the
// camera was; without input it leaves the camera alone. The game's .input file declares the
// FreeCamera context with four actions: FreeCameraMove (Axis2D, X right and Y forward),
// FreeCameraLift (Axis1D, up), FreeCameraLook (Axis2D, X right and Y up) and FreeCameraFast
// (held to fly faster). On a camera in a prefab or a scene:
//
//     [Components.FreeCamera]
//     FlySpeed = 900.0
//
// Switching it on turns the FreeCamera context on, and switching it off turns it off again
class MFreeCamera final : public MBehavior
{
public: // Functions
    /** Constructor */
    MFreeCamera();

    //~ Begin MBehavior
    void OnSetup() override;
    void OnEnable() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End MBehavior

private:
    /** True when the input and all four actions were found */
    [[nodiscard]] bool HasActions() const;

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

    /** The four actions */
    FInputActionId MoveAction;
    FInputActionId LiftAction;
    FInputActionId LookAction;
    FInputActionId FastAction;

    /** Where the camera looks, in degrees: up and down, and about up */
    float Pitch = 0.0f;
    float Yaw = 0.0f;
};
