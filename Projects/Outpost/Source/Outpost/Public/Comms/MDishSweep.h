#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// A dish antenna that sweeps the sky: on the entity that draws the dish's body, it turns its
// PART_Mount child about the mast and tilts that child's PART_Dish child about the axle, each
// back and forth around where it stands in the scene
class MDishSweep final : public MBehavior
{
public: // Functions
    /** Finds the mount and the dish among the children and keeps where they stand */
    void OnStart() override;

    /** Turns the mount and tilts the dish */
    void OnUpdate(float DeltaTime) override;

private: // Variables
    /** How far the mount turns each way, in degrees */
    MPROPERTY(EditAnywhere, Category("Pan"), ClampMin(0.0f), ClampMax(180.0f), Units("\xC2\xB0"))
    float PanRange = 35.0f;

    /** How long one full sweep of the mount takes, in seconds */
    MPROPERTY(EditAnywhere, Category("Pan"), ClampMin(0.1f), Units("s"))
    float PanPeriod = 24.0f;

    /** How far the dish tilts each way, in degrees */
    MPROPERTY(EditAnywhere, Category("Tilt"), ClampMin(0.0f), ClampMax(60.0f), Units("\xC2\xB0"))
    float TiltRange = 12.0f;

    /** How long one full nod of the dish takes, in seconds */
    MPROPERTY(EditAnywhere, Category("Tilt"), ClampMin(0.1f), Units("s"))
    float TiltPeriod = 15.0f;

    /** The mount, which turns about the mast; none when the entity has no such child */
    MEntity Mount{};

    /** The dish, which tilts about the axle; none when the mount has no such child */
    MEntity Dish{};

    /** The mount's turn in the scene, which the sweep swings around */
    FQuat MountRest = FQuat::Identity();

    /** The dish's turn in the scene, which the nod swings around */
    FQuat DishRest = FQuat::Identity();

    /** How far through its sweep the mount is, from 0 to 1 */
    float PanPhase = 0.0f;

    /** How far through its nod the dish is, from 0 to 1 */
    float TiltPhase = 0.0f;
};
