#pragma once

#include "Components/ComponentsTypes.h"
#include "CoreMinimal.h"
#include "Math/FLinearColor.h"
#include "Math/FQuat.h"
#include "Math/FVector.h"

// A corner of a triangle that MRenderer::DrawTriangles draws
struct FRenderVertex final
{
    /** Where it is, in screen pixels */
    FVector2 Position;

    /** Its color, which multiplies the texture */
    FColor Color = FColor::White();

    /** The point of the texture, from 0 to 1 across and down */
    FVector2 TextureCoordinate{};
};

// How a 3D scene is seen and lit: the eye, its lens and exposure, the sun and the sky
struct FSceneView final
{
    /** Where the eye is, in centimeters */
    FVector Eye;

    /** Which way it looks: along its forward axis */
    FQuat Rotation;

    /** Flat or with perspective */
    ECameraProjection Projection = ECameraProjection::Perspective;

    /** The vertical field of view in degrees, with perspective */
    float FieldOfView = 60.0f;

    /** How many centimeters the shorter side shows, without perspective */
    float ViewSize = 1000.0f;

    /** The nearest distance seen, in centimeters */
    float NearClip = 10.0f;

    /** The direction the sun's light travels */
    FVector SunDirection{0.0f, 0.0f, -1.0f};

    /** The sun's light in lux, times its color; black for no sun */
    FLinearColor SunLight;

    /** The sky's light in nits, times its color */
    FLinearColor SkyLight;

    /** True to follow the scene's brightness */
    bool bAutoExposure = true;

    /** The exposure value at ISO 100 when not automatic */
    float ExposureValue = 15.0f;

    /** Stops brighter or darker */
    float ExposureCompensation = 0.0f;

    /** The range automatic exposure stays in */
    float MinimumExposureValue = -4.0f;
    float MaximumExposureValue = 18.0f;

    /** How fast automatic exposure follows, per second */
    float AdaptationSpeed = 1.5f;

    /** How scene light becomes display colors */
    ETonemapper Tonemapper = ETonemapper::AgX;
};
