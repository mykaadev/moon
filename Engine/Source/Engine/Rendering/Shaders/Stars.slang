// The stars: a soft dot for each, added to the sky behind the scene. How bright a star is on the screen is chosen, not
// worked out: next to a sunlit surface a real one shows on no screen. What hides it is real: the light of the air in front

import Atmosphere;
import Common;
import Lighting;

// One star, as the renderer's buffer holds it
struct FStar
{
    // Where it is, in the axes of the galaxy, and its magnitude: less is brighter
    float3 Direction;
    float Magnitude;

    // Its color, as bright as white
    float3 Color;
    float Unused;
};

struct FStarConstants
{
    // The scene's constants, with the stars' axes and their brightness, the view's exposure, and the stars
    FSceneConstants* Scene;
    FExposure* Exposure;
    FStar* Stars;

    // A pixel as a share of the picture, from -1 to 1, and half the width of a star's square, in pixels
    float2 Pixel;
    float Radius;

    // 1 when the planet's ground is drawn
    uint ShowGround;

    // How high the eye is above the ground, and the planet's radius, in kilometers
    float Height;
    float PlanetRadius;

    // The tables of the sky
    uint Transmittance;
    uint SkyView;
};

[[vk::push_constant]]
ConstantBuffer<FStarConstants> Constants;

// The square's half width over the width of its dot's falloff
static const float Falloff = 2.6;

// The brightness of a star of magnitude 0, and how much of it, as a power of ten, a magnitude takes. The real 0.4 would
// leave only a few stars on a screen
static const float FirstBrightness = 3.0;
static const float MagnitudeStep = 0.28;

struct FStarOutput
{
    float4 Position : SV_Position;

    // The place in the square, in widths of the falloff, and the star's light
    float2 Place : TEXCOORD0;
    nointerpolation float3 Color : COLOR0;
};

// True when something that the sky's picture shows covers the sky along Direction
bool IsCovered(float3 Direction)
{
    FSceneConstants* Scene = Constants.Scene;
    const bool bGround = Constants.ShowGround != 0 && Direction.z < HorizonCosine(Constants.PlanetRadius, Constants.Height);
    const bool bSun = length(Direction - Scene.SkySunDirection) < SunRadius;
    const bool bMoon = length(Direction - Scene.MoonDirection) < Scene.MoonRadius;
    return bGround || bSun || bMoon;
}

// Corner Vertex % 6 of the square of star Vertex / 6; a star that does not show has no area
[shader("vertex")]
FStarOutput VertexMain(uint Vertex : SV_VertexID)
{
    FSceneConstants* Scene = Constants.Scene;
    const FStar Star = Constants.Stars[Vertex / 6];
    FStarOutput Output;
    Output.Position = float4(0.0, 0.0, 0.0, 1.0);
    Output.Place = float2(0.0);
    Output.Color = float3(0.0);
    const float3 Direction = Scene.GalaxyX * Star.Direction.x + Scene.GalaxyY * Star.Direction.y + Scene.GalaxyZ * Star.Direction.z;
    const float4 Middle = Transform(Scene.ViewProjection, float4(Direction, 0.0));
    if (Middle.w <= 0.0 || Constants.Exposure.Measured < 0.5 || IsCovered(Direction))
    {
        return Output;
    }

    // The sky in front of it, then the air
    const float Radius = Constants.PlanetRadius;
    const float3 Through = FromSpace(Constants.Transmittance, Radius, Constants.Height, Direction.z);
    const float3 Sky = ReadSkyAbove(Constants.SkyView, Radius, Constants.Height, Direction, Scene.SkySunDirection).rgb
                       * (AboveAir(Scene.SkySunLight) / TableSun) + Scene.NightAir * (1.0 - Through);
    const float Shown = saturate((StarLimit(Luminance(Sky), Constants.Exposure.Exposure) - Star.Magnitude) / 1.5);
    if (Shown <= 0.0)
    {
        return Output;
    }
    const float Brightness = FirstBrightness * pow(10.0, -MagnitudeStep * Star.Magnitude) * Scene.StarBrightness;
    Output.Color = Star.Color * Through * (Brightness * Shown);

    static const float2 Corners[6] = { float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1) };
    const float2 Corner = Corners[Vertex % 6];
    Output.Place = Corner * Falloff;
    Output.Position = float4(Middle.xy + Corner * Constants.Pixel * (Constants.Radius * Middle.w), 0.0, Middle.w);
    return Output;
}

// The dot's light. Its opacity is 0, so it changes nothing of how the sky counts for the exposure
[shader("fragment")]
float4 FragmentMain(FStarOutput Input) : SV_Target
{
    return float4(Input.Color * exp(-0.5 * dot(Input.Place, Input.Place)), 0.0);
}
