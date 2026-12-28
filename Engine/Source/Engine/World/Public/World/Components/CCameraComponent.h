#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"

// What the player sees: the engine draws from the active camera with top priority
struct CCameraComponent final
{
    /** How much of the world fits on the shorter side of the screen, in centimeters */
    MPROPERTY(EditAnywhere, Category("Lens"), Units("cm"), EditCondition("Projection == Orthographic"), ClampMin(1.0f))
    float ViewSize = 1000.0f;

    /** Of two active cameras, the one with the higher priority is used */
    MPROPERTY(EditAnywhere, Advanced)
    int32 Priority = 0;

    /** False to stop using this camera */
    MPROPERTY(EditAnywhere)
    bool bActive = true;

    /** Flat for 2D or with perspective for 3D */
    MPROPERTY(EditAnywhere, Category("Lens"))
    ECameraProjection Projection = ECameraProjection::Orthographic;

    /** The vertical field of view in degrees, with perspective */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"), EditCondition("Projection == Perspective"), Category("Lens"), ClampMin(1.0f), ClampMax(170.0f))
    float FieldOfView = 60.0f;

    /** The nearest distance it sees, in centimeters */
    MPROPERTY(EditAnywhere, Advanced, Units("cm"), EditCondition("Projection == Perspective"), Category("Lens"), ClampMin(0.01f))
    float NearClip = 10.0f;

    /** How it exposes scene light and turns it into display colors */
    MPROPERTY(EditAnywhere, Category("Exposure"))
    FExposureSettings Exposure;

    /** The share of light spread around bright light as in a real lens; 0 for none */
    MPROPERTY(EditAnywhere, Advanced, Category("Bloom"), ClampMin(0.0f), ClampMax(1.0f))
    float BloomIntensity = 0.04f;
};
