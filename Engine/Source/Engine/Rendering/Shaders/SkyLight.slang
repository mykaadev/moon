// The light the sky gives a scene: adds up the sky view to what a surface facing straight up and one facing
// straight down receive, with the glow of the moon and the stars, and lets the light of the sun or the moon through
// the air down to the eye. Writes all three into the scene's constants, where the surfaces' light reads them

import Atmosphere;
import Common;
import Lighting;

struct FSkyLightConstants
{
    // The scene's constants, with the light of the sky's sun and that of the meshes on the ground at noon
    FSceneConstants* Scene;

    // How high the eye is above the ground, and the planet's radius, in kilometers
    float Height;
    float PlanetRadius;

    // The share of light the ground sends back up, and how high the light of the meshes stands: the sine of its height
    float3 GroundColor;
    float LightCosine;

    // 1 when that light is the moon's
    uint Moonlight;

    // The tables
    uint Transmittance;
    uint SkyView;
    uint GroundLight;
};

[[vk::push_constant]]
ConstantBuffer<FSkyLightConstants> Constants;

// Threads in the group, and the rows and columns of directions they read
static const uint Threads = 256;
static const uint Side = 32;

// The light of all the stars on the ground, in lux
static const float Starlight = 0.01;

groupshared float3 Ups[Threads];
groupshared float3 Downs[Threads];

[shader("compute")]
[numthreads(256, 1, 1)]
void SkyLightMain(uint Thread : SV_GroupIndex)
{
    // Each thread reads four directions, spread as a flat surface weighs them; one half around is the mirror of the other
    const float3 Sun = Constants.Scene.SkySunDirection;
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
    const float3 Scale = AboveAir(Constants.Scene.SkySunLight) / (TableSun * float(Side * Side));
    const float3 Above = AboveAir(Constants.Scene.SunLight);
    const float3 Light = Above * SunFromSpace(Constants.Transmittance, Constants.PlanetRadius, Constants.Height, Constants.LightCosine);

    // The sky's picture holds only the light of the sun. The moon makes the air glow too, as a table says for the ground, and
    // the ground sends back its light and that of the stars
    float3 Glow = float3(Starlight * Constants.Scene.StarBrightness / Pi);
    float3 Below = float3(0.0);
    if (Constants.Moonlight != 0)
    {
        Glow += Above / TableSun * ReadGroundLight(Constants.GroundLight, Constants.LightCosine) * exp(-Constants.Height / RayleighHeight);
        Below = Light * (max(Constants.LightCosine, 0.0) / Pi);
    }
    const float3 Night = float3(Starlight * Constants.Scene.StarBrightness) + (Constants.Moonlight != 0 ? Light : float3(0.0));
    Constants.Scene.NightAir = Night / (4.0 * Pi);
    Constants.Scene.SunLight = Light;
    Constants.Scene.AmbientSky = Ups[0] * Scale + Glow;
    Constants.Scene.AmbientGround = Downs[0] * Scale + Constants.GroundColor * (Glow + Below);
}
