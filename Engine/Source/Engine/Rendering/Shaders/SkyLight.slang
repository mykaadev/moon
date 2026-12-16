// The light the sky gives a scene: adds up the sky view to what a surface facing straight up and one facing
// straight down receive, and lets the sun through the air down to the eye. Writes all three into the scene's
// constants, where the surfaces' light reads them

import Atmosphere;
import Common;
import Lighting;

struct FSkyLightConstants
{
    // The scene's constants, with the sun's light on the ground at noon
    FSceneConstants* Scene;

    // How high the eye is above the ground, and the planet's radius, in kilometers
    float Height;
    float PlanetRadius;

    // The direction of the sun
    float3 SunDirection;

    // The tables
    uint Transmittance;
    uint SkyView;
};

[[vk::push_constant]]
ConstantBuffer<FSkyLightConstants> Constants;

// Threads in the group, and the rows and columns of directions they read
static const uint Threads = 256;
static const uint Side = 32;

groupshared float3 Ups[Threads];
groupshared float3 Downs[Threads];

[shader("compute")]
[numthreads(256, 1, 1)]
void SkyLightMain(uint Thread : SV_GroupIndex)
{
    // Each thread reads four directions, spread as a flat surface weighs them; one half around is the mirror of the other
    const float3 Sun = Constants.SunDirection;
    const float Around = dot(Sun.xy, Sun.xy) > 1e-12 ? atan2(Sun.y, Sun.x) : 0.0;
    float3 Up = float3(0.0);
    float3 Down = float3(0.0);
    for (uint Sample = 0; Sample < 4; ++Sample)
    {
        const uint Index = Thread * 4 + Sample;
        const float Cosine = sqrt((float(Index / Side) + 0.5) / float(Side));
        const float Turn = Around + Pi * (float(Index % Side) + 0.5) / float(Side);
        const float Out = sqrt(1.0 - Cosine * Cosine);
        const float2 Flat = float2(cos(Turn), sin(Turn)) * Out;
        Up += ReadSkyView(Constants.SkyView, Constants.PlanetRadius, Constants.Height, float3(Flat, Cosine), Sun).rgb;
        Down += ReadSkyView(Constants.SkyView, Constants.PlanetRadius, Constants.Height, float3(Flat, -Cosine), Sun).rgb;
    }
    Ups[Thread] = Up;
    Downs[Thread] = Down;
    GroupMemoryBarrierWithGroupSync();
    for (uint Stride = Threads / 2; Stride > 0; Stride >>= 1)
    {
        if (Thread < Stride)
        {
            Ups[Thread] += Ups[Thread + Stride];
            Downs[Thread] += Downs[Thread + Stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (Thread != 0)
    {
        return;
    }
    const float3 Above = AboveAir(Constants.Scene.SunLight);
    const float3 Scale = Above / (TableSun * float(Side * Side));
    Constants.Scene.SunLight = Above * SunFromSpace(Constants.Transmittance, Constants.PlanetRadius, Constants.Height, Sun.z);
    Constants.Scene.AmbientSky = Ups[0] * Scale;
    Constants.Scene.AmbientGround = Downs[0] * Scale;
}
