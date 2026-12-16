// The sky behind a scene, and below it the planet's ground or more of the sky, read from the sky view, with the sun's
// disk on top.
// One triangle at the farthest depth, so it shows only where no surface is

import Atmosphere;
import Common;

struct FSkyConstants
{
    // The view's exposure
    FExposure* Exposure;

    // How high the eye is above the ground, and the planet's radius, in kilometers
    float Height;
    float PlanetRadius;

    // Where the middle of the picture looks
    float3 Forward;
    uint Transmittance;

    // The way from the picture's middle to its right edge, and to its top edge, a centimeter in front of the eye
    float3 Right;
    uint SkyView;
    float3 Up;
    uint Unused0;

    // The direction of the sun, and 1 to draw the planet's ground
    float3 SunDirection;
    uint ShowGround;

    // The sun's light on the ground at noon, in lux
    float3 SunLight;
};

[[vk::push_constant]]
ConstantBuffer<FSkyConstants> Constants;

// The brightest the sun's disk gets once exposed: the real one is many times more, which no screen shows, and it
// would fill the picture with glow
static const float BrightestDisk = 1000.0;

// How far above the planet's edge the sky is taken that goes on below it, as a cosine, so no ground mixes in
static const float HorizonStep = 1e-4;

// One triangle that covers the picture, at the farthest depth
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    const float2 Corner = (Input.TextureCoordinate * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Ray = normalize(Constants.Forward + Constants.Right * Corner.x + Constants.Up * Corner.y);
    const float3 Pixel = ddx(Ray);
    const float3 Sun = Constants.SunDirection;
    const float3 Above = AboveAir(Constants.SunLight);

    // Without the ground, the sky just above the horizon goes on down
    const float Horizon = HorizonCosine(Constants.PlanetRadius, Constants.Height);
    float3 Look = Ray;
    const bool bBelow = Constants.ShowGround == 0 && Ray.z < Horizon + HorizonStep;
    if (bBelow)
    {
        Look.z = Horizon + HorizonStep;
        Look.xy *= sqrt((1.0 - Look.z * Look.z) / max(dot(Ray.xy, Ray.xy), 1e-12));
    }
    const float4 Seen = ReadSkyView(Constants.SkyView, Constants.PlanetRadius, Constants.Height, Look, Sun);
    float3 Color = Seen.rgb * (Above / TableSun) * Constants.Exposure.Exposure;

    // The sun's disk, its edge one pixel soft, above the planet's edge
    const float Cover = saturate((SunRadius - length(Ray - Sun)) / max(length(Pixel), 1e-7) + 0.5);
    if (Cover > 0.0 && Ray.z > Horizon)
    {
        float3 Disk = Above * FromSpace(Constants.Transmittance, Constants.PlanetRadius, Constants.Height, Ray.z)
                      * (Constants.Exposure.Exposure / (Pi * SunRadius * SunRadius));
        Disk *= min(1.0, BrightestDisk / max(max(Disk.r, max(Disk.g, Disk.b)), 1e-6));
        Color += Disk * Cover;
    }

    // The exposure counts a pixel by two less its opacity: a surface fully, black space and the sky below the horizon
    // not at all
    return float4(min(Color, 60000.0), bBelow ? 2.0 : 2.0 - Seen.a);
}
