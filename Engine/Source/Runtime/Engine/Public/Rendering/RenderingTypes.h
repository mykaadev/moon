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

    /** The number RequestLightProbe returned when this reading was asked for */
    uint32 Request = 0;
};

// Whether a shape drawn in a 3D scene is hidden behind the scene's surfaces
enum class EDepthTest : uint8
{
    Tested, // Hidden where the scene is nearer
    OnTop,  // Always seen
};

// What a shape drawn in a 3D scene is
enum class EShapeKind : uint32
{
    Line,      // A line between two points, some pixels wide
    Point,     // A square some pixels across
    Billboard, // A textured square facing the eye, some centimeters across
};

// A rectangle of texels in a shadow map, from its top-left corner
struct FShadowMapArea final
{
    /** The first column and row, in texels */
    int32 Left = 0;
    int32 Top = 0;

    /** The texels across and down; 0 for an empty area */
    int32 Width = 0;
    int32 Height = 0;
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

    /** How much of the sun's and the sky's light the ground sends back up, per color; black for no light from below */
    FLinearColor GroundAlbedo;

    /** How the eye exposes the scene's light and turns it into display colors */
    FExposureSettings Exposure{};

    /** The share of the scene's light that bloom spreads around, from 0 to 1 */
    float BloomIntensity = 0.04f;

    /** True when the sun casts shadows */
    bool bSunShadows = false;

    /** How the sun's shadows are cut into cascades and drawn */
    FShadowSettings Shadows{};

    /** What the view shows */
    ESceneViewMode ViewMode = ESceneViewMode::Lit;
};

// A point or spot light as it is drawn this frame, in the world
struct FRenderLight final
{
    /** Where it is, in centimeters */
    FVector Position;

    /** The direction it shines along, for a spot light */
    FVector Direction{1.0f, 0.0f, 0.0f};

    /** Its brightness along its axis in candela, times its color */
    FLinearColor Intensity;

    /** How far it reaches, in centimeters; a light reaching 0 gives no light */
    float Range = 0.0f;

    /** The cosine of the angle from its axis inside which it shines fully */
    float CosInner = -1.0f;

    /** The cosine of the angle from its axis where its light ends, always below the inner one so the cone fades between them; below -1 for a point light, which shines all around */
    float CosOuter = -2.0f;
};
