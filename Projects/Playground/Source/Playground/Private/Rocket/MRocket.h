#pragma once

#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Math/FDoubleVector.h"
#include "World/MBehavior.h"

// A rocket that the player can fly to space and back. Put it on an entity with a Seat, a Body 3D of fixed rotation and a
// Collider 3D, its feet at the entity. A child named Figure leans as it flies, and a child named Flame burns under it.
// It hovers when no key is down, and its top speed grows with the height: slow at the ground, fast in the empty sky.
// It knows the place where the game starts it as its pad, and flies back there by itself with the action FlyHome
class MRocket final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnSetup() override;
    void OnUpdate(float DeltaTime) override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDisable() override;
    //~ End MBehavior

    /** Flies until the next call: InSide along the ground, up to 1 long, and InUp from -1, down, to 1, up */
    void Fly(const FVector& InSide, float InUp);

    /** Flies back to the pad and lands, until Fly asks for something else */
    void FlyHome() { bHoming = true; }

    /** How high it is above its pad, in centimeters */
    [[nodiscard]] float GetHeight() const;

    /** True when its feet are on something */
    [[nodiscard]] bool IsStanding() const { return bStanding; }

private: // Functions
    /** Reads the keys of the driver */
    void ReadInput();

    /** The velocity that the driver asks for at Place, from the pad, in centimeters per second */
    [[nodiscard]] FVector ComputeAskedVelocity(const FVector& Place, float TopSpeed) const;

    /** The velocity that takes it home from Place, from the pad, in centimeters per second */
    [[nodiscard]] FVector ComputeHomeVelocity(const FVector& Place, float TopSpeed) const;

    /** Looks for something under its feet */
    [[nodiscard]] bool FindGround() const;

    /** Leans the figure, and makes the flame as long as it pushes */
    void UpdateLooks(float DeltaTime);

    /** Tells the driver how high and how fast it is, and what to press */
    void UpdateTexts() const;

private: // Variables
    /** Its top speed at the pad, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm/s"))
    float GroundSpeed = 2000.0f;

    /** How much its top speed grows with each centimeter of height, per second */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Higher gets to space sooner"))
    float SpeedPerHeight = 0.15f;

    /** How far it flies from its pad, up and to each side, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Range = 15000000.0f;

    /** How deep it flies under its pad, in centimeters: down to the sea */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Depth = 600.0f;

    /** How far it leans at its top speed to a side, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f), Units("\xC2\xB0"))
    float LeanAngle = 18.0f;

    /** The player's input, owned by the session; null in a world without it */
    class MInput* Input = nullptr;

    /** Lets the driver in and out; null when the entity has none */
    class MSeat* Seat = nullptr;

    /** The actions of the driver */
    FInputActionId MoveAction;
    FInputActionId RiseAction;
    FInputActionId SinkAction;
    FInputActionId HomeAction;

    /** The children that it moves; invalid for none */
    MEntity Figure;
    MEntity Flame;

    /** Where it started, in the universe, in centimeters */
    FDoubleVector Pad;

    /** The way along the ground that it is asked to fly, up to 1 long */
    FVector Side;

    /** How much it is asked to fly up, from -1 to 1 */
    float Up = 0.0f;

    /** How long the flame is now: 0 for none, 1 for full power */
    float Burn = 0.0f;

    /** How long it has burned, in seconds, which makes the flame flicker */
    float BurnTime = 0.0f;

    /** True while it flies home by itself */
    bool bHoming = false;

    /** True when its feet are on something */
    bool bStanding = true;

    /** True while someone flies it */
    bool bFlown = false;
};
