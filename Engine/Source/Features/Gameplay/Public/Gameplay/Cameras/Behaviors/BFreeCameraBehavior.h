#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// A camera that flies free to look around a scene or take pictures
class BFreeCameraBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End BBehavior

private: // Functions
    /** True when the input and all four actions were found */
    [[nodiscard]] bool HasActions() const;

    /** True while its entity is the camera the world is seen through */
    [[nodiscard]] bool IsViewed() const;

    /** Turns the context off, when it turned it on */
    void LetGo();

private: // Variables
    /** The input context that holds the actions */
    static constexpr FStringView ContextName = "FreeCamera";

    /** Flying speed, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm/s"))
    float FlySpeed = 900.0f;

    /** How many times faster it flies while FreeCameraFast is held */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FastMultiplier = 5.0f;

    /** How fast it turns at full look, in degrees per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("\xC2\xB0/s"))
    float TurnRate = 80.0f;

    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** Flies along the ground: X right, Y forward */
    FInputActionId MoveAction;

    /** Flies straight up or down */
    FInputActionId LiftAction;

    /** Turns: X right, Y up */
    FInputActionId LookAction;

    /** Held to fly faster */
    FInputActionId FastAction;

    /** True while it keeps the context on */
    bool bFlying = false;
};
