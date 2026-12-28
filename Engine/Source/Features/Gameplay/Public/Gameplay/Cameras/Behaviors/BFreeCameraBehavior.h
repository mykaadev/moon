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
    /** Flying speed, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm/s"))
    float FlySpeed = 900.0f;

    /** How many times faster it flies while the player holds the Fast action */
    MPROPERTY(EditAnywhere, ClampMin(1.0f))
    float FastMultiplier = 5.0f;

    /** How fast it turns at full look, in degrees per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("\xC2\xB0/s"))
    float TurnRate = 80.0f;

    /** The input context that holds the actions; it is on while the player sees through this camera */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Context"), Suggestions("InputContexts"))
    FString ContextName = FString("FreeCamera");

    /** The input action that flies along the ground: X to the right and Y forward */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Move Action"), Suggestions("InputActions"))
    FString MoveName = FString("FreeCameraMove");

    /** The input action that flies straight up and down */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Lift Action"), Suggestions("InputActions"))
    FString LiftName = FString("FreeCameraLift");

    /** The input action that turns it: X to the right and Y up */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Look Action"), Suggestions("InputActions"))
    FString LookName = FString("FreeCameraLook");

    /** The input action to hold to fly faster */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Fast Action"), Suggestions("InputActions"))
    FString FastName = FString("FreeCameraFast");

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
