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

private:
    /** The child of Parent that draws the part Part, or none */
    [[nodiscard]] static MEntity FindPartChild(MEntity Parent, FStringView Part);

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

    /** The mount and the dish, or none when the entity has no such children */
    MEntity Mount{};
    MEntity Dish{};

    /** Their turns in the scene, which the sweep swings around */
    FQuat MountRest = FQuat::Identity();
    FQuat DishRest = FQuat::Identity();

    /** The seconds since the sweep started */
    float Time = 0.0f;
};
