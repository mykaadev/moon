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

// What a 3D view shows
enum class ESceneViewMode : uint8
{
    /** The lit scene, exposed and tonemapped */
    Lit,

    /** Each pixel's brightness in stops from middle gray, as a fixed ramp of colors */
    ExposureFalseColor,
};

// The scene's light at one pixel of a view, read back from the GPU
struct FLightProbe final
{
    /** The pixel, from the top-left corner of the view */
    FVector2 Pixel;

    /** The light there in nits, per color */
    FLinearColor Light;

    /** Its luminance, in nits */
    float Luminance = 0.0f;

    /** The exposure value at ISO 100 that a light meter gives for it */
    float Ev100 = 0.0f;

    /** Stops above (positive) or below middle gray, as the view is exposed */
    float Stops = 0.0f;

    /** The view's exposure value at ISO 100 */
    float ViewEv100 = 0.0f;
};

// Whether a shape drawn in a 3D scene is hidden behind the scene's surfaces
enum class EDepthTest : uint8
{
    Tested, // Hidden where the scene is nearer
    OnTop,  // Always seen
};

// How a 3D scene is seen and lit: the eye, its lens and exposure, the sun and the sky
struct FSceneView final
{
    /** Names the view from frame to frame, so it keeps its exposure; 0 names it by its target and its order among the target's scenes */
    uint64 ViewKey = 0;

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

    /** The share of the scene's light that bloom spreads around, from 0 to 1 */
    float BloomIntensity = 0.04f;

    /** True when the sun casts shadows */
    bool bSunShadows = false;

    /** How far from the eye the sun's shadows reach, in centimeters */
    float ShadowDistance = 20000.0f;

    /** How many cascades split the shadow distance, from 1 to 4 */
    int32 ShadowCascades = 4;

    /** How the cascades split it: 0 into even lengths, 1 into lengths that grow by the same factor */
    float ShadowCascadeDistribution = 0.8f;

    /** The texels across each cascade's shadow map */
    int32 ShadowResolution = 2048;

    /** How far a surface is moved toward the sun before it is compared with the shadow map, in texels */
    float ShadowDepthBias = 1.0f;

    /** How far a surface is moved out along its normal before it is compared with the shadow map, in texels */
    float ShadowNormalBias = 1.5f;

    /** What the view shows */
    ESceneViewMode ViewMode = ESceneViewMode::Lit;
};
