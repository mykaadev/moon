#pragma once

#include "Audio/AudioTypes.h"
#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Run/RunTypes.h"
#include "World/MBehavior.h"

// Steers the ship by its body's velocity: turns, thrusts and brakes from the player's actions,
// or from controls that it is given. Its engine rumbles while it thrusts, and it bumps into
// what it touches
class MShipController final : public MBehavior
{
public: // Functions
    /** Finds the run, the player's actions and the world's sounds, and listens for touches */
    void OnSetup() override;

    /** Stops the engine's rumble */
    void OnDisable() override;

    /** Reads the controls, then turns, thrusts and brakes the ship */
    void OnFixedUpdate(float FixedDeltaTime) override;

    /** True while the engine fires */
    [[nodiscard]] bool IsThrusting() const { return bThrusting; }

    /** How the ship turns now: 1 left, -1 right, 0 straight */
    [[nodiscard]] float GetTurning() const { return Turning; }

public: // Variables
    /** What the ship is asked to do in the next step */
    MPROPERTY(VisibleAnywhere)
    FShipControls Controls{};

    /** True while it reads the player's actions into Controls */
    bool bReadsInput = false;

    /** Speed gained each second while thrusting, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Flight"), ClampMin(0.0f))
    float Thrust = 900.0f;

    /** Speed lost each second while braking, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Flight"), ClampMin(0.0f))
    float Brake = 1200.0f;

    /** Turning speed, in degrees per second */
    MPROPERTY(EditAnywhere, Category("Flight"), ClampMin(0.0f))
    float TurnRate = 220.0f;

    /** Share of the speed lost each second without thrust */
    MPROPERTY(EditAnywhere, Category("Flight"), ClampMin(0.0f))
    float Drag = 0.6f;

    /** Fastest speed, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Flight"), ClampMin(0.0f))
    float TopSpeed = 900.0f;

    /** The engine's rumble, a loop while thrusting */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue ThrustSound{.Volume = 0.45f};

    /** A bump into a rock or a wall, louder the faster the ship goes */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue BumpSound{.Volume = 0.8f};

private:
    /** Bumps into what the ship began to touch, unless it is a sensor */
    void OnTouchBegin(const struct FTouch2D& Touch);

private: // Variables
    /** The run, or null outside one */
    class MMiningRun* Run = nullptr;

    /** The player's input, or null in a world without it */
    class MInput* Input = nullptr;

    /** Turns the ship */
    FInputActionId TurnAction;

    /** Fires the engine */
    FInputActionId ThrustAction;

    /** Slows the ship down */
    FInputActionId BrakeAction;

    /** Turns the mining laser on */
    FInputActionId MineAction;

    /** True while the engine fires */
    bool bThrusting = false;

    /** How the ship turns now, from -1 to 1 */
    float Turning = 0.0f;

    /** The world's sounds, or null in a world without them */
    class MSoundPlayer* Sounds = nullptr;

    /** The engine's rumble while it plays */
    FSoundHandle ThrustLoop{};
};
