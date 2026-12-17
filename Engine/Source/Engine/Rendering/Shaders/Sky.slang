// The sky behind a scene, and below it the planet's ground, read from the sky view

import Atmosphere;
import Common;
import Lighting;
import Noise;

struct FSkyConstants
{
    // The scene's constants, with the sun, the stars and the moon of the sky, and the view's exposure
    FSceneConstants* Scene;
    FExposure* Exposure;

    // How high the eye is above the ground, and the planet's radius, in kilometers
    float Height;
    float PlanetRadius;

    // 1 to draw the planet's ground
    uint ShowGround;
    uint Unused0;

    // Where the middle of the picture looks
    float3 Forward;
    uint Transmittance;

    // The way from the picture's middle to its right and top edges
    float3 Right;
    uint SkyView;
    float3 Up;
};

[[vk::push_constant]]
ConstantBuffer<FSkyConstants> Constants;

// The brightest the sun's and moon's disks get once exposed
static const float BrightestSun = 1000.0;
static const float BrightestMoon = 1.5;

// How bright the Milky Way is at its brightest, and the star magnitude it goes with
static const float MilkyWayLight = 0.16;
static const float MilkyWayMagnitude = 4.5;

// The seas of the moon: where each one's middle is, and how far it reaches
static const float3 Seas[12] = {
    float3(-16.0, 33.0, 0.33), float3(18.0, 28.0, 0.19), float3(31.0, 8.0, 0.24), float3(59.0, 17.0, 0.15),
    float3(51.0, -8.0, 0.20), float3(35.0, -15.0, 0.11), float3(-17.0, -21.0, 0.20), float3(-39.0, -24.0, 0.13),
    float3(-55.0, 20.0, 0.36), float3(-50.0, -2.0, 0.26), float3(-28.0, 4.0, 0.22), float3(4.0, 12.0, 0.09)
};

// One triangle that covers the picture, at the farthest depth
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Light made no brighter than Brightest, its color kept
float3 Limit(float3 Light, float Brightest)
{
    return Light * min(1.0, Brightest / max(max(Light.r, max(Light.g, Light.b)), 1e-6));
}

// The share of light the moon's ground sends back where its normal is Normal
float GetMoonGround(float3 Normal)
{
    float Depth = 0.0;
    for (int Index = 0; Index < 12; ++Index)
    {
        const float2 Place = radians(Seas[Index].xy);
        const float3 Middle = float3(sin(Place.x) * cos(Place.y), sin(Place.y), cos(Place.x) * cos(Place.y));
        const float Away = acos(clamp(dot(Normal, Middle), -1.0, 1.0)) / Seas[Index].z;
        Depth += exp(-1.1 * Away * Away);
    }
    const float Sea = smoothstep(0.24, 0.62, Depth + 1.1 * (Layers(Normal * 4.0 + 11.0, 6) - 0.5));
    const float3 Crater = float3(-0.14, -0.68, 0.72);
    const float Rays = exp(-8.0 * acos(clamp(dot(Normal, Crater), -1.0, 1.0)));
    const float Spots = Layers(Normal * 22.0 + 3.0, 3) - 0.5;
    return lerp(0.92, 0.50, Sea) + 0.25 * Rays * (1.0 - 0.6 * Sea) + 0.22 * Spots;
}

// The moon's disk along Ray as exposed light, and the share of the pixel it covers
float4 GetMoon(float3 Ray, float Pixel)
{
    FSceneConstants* Scene = Constants.Scene;
    if (Scene.MoonRadius <= 0.0 || dot(Ray, Scene.MoonDirection) <= 0.0)
    {
        return float4(0.0);
    }
    const float2 Place = float2(dot(Ray, Scene.MoonRight), dot(Ray, Scene.MoonUp)) / Scene.MoonRadius;
    const float Away = length(Place);
    const float Cover = saturate((1.0 - Away) * Scene.MoonRadius / Pixel + 0.5);
    if (Cover <= 0.0)
    {
        return float4(0.0);
    }

    // Its dust sends light back where it came from, so a full moon is bright to its edge
    const float3 Normal = float3(Place / max(Away, 1.0), sqrt(saturate(1.0 - Away * Away)));
    const float3 Sun = float3(dot(Scene.SkySunDirection, Scene.MoonRight), dot(Scene.SkySunDirection, Scene.MoonUp),
                              -dot(Scene.SkySunDirection, Scene.MoonDirection));
    const float Facing = max(dot(Normal, Sun), 0.0);
    const float Shine = lerp(Facing, min(2.0 * Facing / max(Facing + Normal.z, 1e-4), 1.0), 0.7);

    // The side in shadow has a little light from the planet
    static const float Earthshine = 0.006;
    const float3 Light = Limit(Scene.MoonLight * Constants.Exposure.Exposure, BrightestMoon);
    return float4(Light * (GetMoonGround(Normal) * max(Shine, Earthshine)), Cover);
}

// The Milky Way along Ray, as exposed light above the air
float3 GetMilkyWay(float3 Ray)
{
    FSceneConstants* Scene = Constants.Scene;
    const float3 Place = float3(dot(Ray, Scene.GalaxyX), dot(Ray, Scene.GalaxyY), dot(Ray, Scene.GalaxyZ));
    const float2 Point = float2(0.5 + atan2(Place.y, Place.x) / (2.0 * Pi), 0.5 - asin(clamp(Place.z, -1.0, 1.0)) / Pi);
    return WrappedTextures[NonUniformResourceIndex(Scene.MilkyWay)].SampleLevel(Point, 0.0).rgb
           * (MilkyWayLight * Scene.MilkyWayBrightness);
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    FSceneConstants* Scene = Constants.Scene;
    const float2 Corner = (Input.TextureCoordinate * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Ray = normalize(Constants.Forward + Constants.Right * Corner.x + Constants.Up * Corner.y);
    const float Pixel = max(length(ddx(Ray)), 1e-7);
    const float3 Sun = Scene.SkySunDirection;
    const float3 Above = AboveAir(Scene.SkySunLight);

    // Without the ground, the sky just above the horizon goes on down
    const float Horizon = HorizonCosine(Constants.PlanetRadius, Constants.Height);
    const bool bBelow = Constants.ShowGround == 0 && Ray.z < LowestSky(Constants.PlanetRadius, Constants.Height);
    const float4 Seen = bBelow ? ReadSkyAbove(Constants.SkyView, Constants.PlanetRadius, Constants.Height, Ray, Sun)
                               : ReadSkyView(Constants.SkyView, Constants.PlanetRadius, Constants.Height, Ray, Sun);
    const float3 Through = FromSpace(Constants.Transmittance, Constants.PlanetRadius, Constants.Height, Ray.z);
    const float3 Air = Seen.rgb * (Above / TableSun) + Scene.NightAir * (1.0 - Through);

    // What lies behind the air: the Milky Way, the sun's disk and the moon
    const float Stars = StarLimit(Luminance(Air), Constants.Exposure.Exposure);
    const bool bSpace = Ray.z > Horizon;
    const bool bMilkyWay = Scene.MilkyWay != 0 && Constants.Exposure.Measured > 0.5 && (bSpace || bBelow);
    const float Dark = bMilkyWay ? saturate((Stars - MilkyWayMagnitude) / 2.0) : 0.0;
    const float Cover = bSpace ? saturate((SunRadius - length(Ray - Sun)) / Pixel + 0.5) : 0.0;
    const float4 Moon = bSpace ? GetMoon(Ray, Pixel) : float4(0.0);
    float3 Color = Air * Constants.Exposure.Exposure;
    if (Dark > 0.0 || Cover > 0.0 || Moon.a > 0.0)
    {
        const float3 Disk = Above * Through * (Constants.Exposure.Exposure / (Pi * SunRadius * SunRadius));
        float3 Behind = Dark > 0.0 ? GetMilkyWay(Ray) * Through * Dark : float3(0.0);
        Behind = lerp(Behind, Limit(Disk, BrightestSun), Cover);
        Color += lerp(Behind, Moon.rgb * Through, Moon.a);
    }

    // The exposure counts a pixel by two less its opacity
    const float Counted = Seen.a * saturate((6.5 - StarLimit(Luminance(Air))) / 2.5);
    return float4(min(Color, 60000.0), bBelow ? 2.0 : 2.0 - Counted);
}
