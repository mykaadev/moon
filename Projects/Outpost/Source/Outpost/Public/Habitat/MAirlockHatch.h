#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// An airlock hatch that opens as a vehicle comes near: on an entity whose Collider 3D is a sensor
// in front of the airlock, it swings its parent's PART_Hatch child open about the hinge while a
// collider of the Opens For Layer is inside the sensor, and shut again once the last one has left
class MAirlockHatch final : public MBehavior
{
public: // Functions
    /** Listens for what comes into and leaves the sensor */
    void OnSetup() override;

    /** Finds the hatch beside the sensor and keeps where it stands shut */
    void OnStart() override;

    /** Swings the hatch toward open while a vehicle is inside, toward shut otherwise */
    void OnUpdate(float DeltaTime) override;

private:
    /** Counts a collider of the Opens For Layer that came into the sensor */
    void OnTouchBegin(const struct FTouch3D& Touch);

    /** Counts a collider of the Opens For Layer that left the sensor */
    void OnTouchEnd(MEntity Other);

    /** True when Other's Collider 3D is on the Opens For Layer */
    [[nodiscard]] bool OpensFor(MEntity Other) const;

private: // Variables
    /** The collider layer that opens the hatch, so cargo left by the airlock keeps it shut */
    MPROPERTY(EditAnywhere, Category("Hatch"))
    FString OpensForLayer{"Vehicle"};

    /** How far the hatch swings open about its hinge, in degrees; a negative angle swings it the other way */
    MPROPERTY(EditAnywhere, Category("Hatch"), ClampMin(-170.0f), ClampMax(170.0f), Units("\xC2\xB0"))
    float OpenAngle = 100.0f;

    /** How fast the hatch swings, in degrees per second */
    MPROPERTY(EditAnywhere, Category("Hatch"), ClampMin(1.0f), Units("\xC2\xB0/s"))
    float SwingSpeed = 70.0f;

    /** The hatch, or none when the parent has no PART_Hatch child */
    MEntity Hatch{};

    /** The hatch's turn when shut, as the scene places it */
    FQuat HatchRest = FQuat::Identity();

    /** How far open the hatch stands, in degrees from shut toward Open Angle */
    float Angle = 0.0f;

    /** How many colliders of the Opens For Layer are inside the sensor */
    int32 Inside = 0;
};
