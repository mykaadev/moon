// The air between the eye and the scene: the sky's haze, which fades far surfaces into the sky behind them, and a fog
// that lies over a height, lit by the sun and the light from all around. How much of each lies on a way has an exact
// formula, so neither has steps. Only the fog that lies in the sun's shadows is followed along the way, in an image of
// half the size: marched, then smoothed, then read by the last step

import Atmosphere;
import Common;
import Lighting;

struct FFogConstants
{
    // The scene's constants, with the light that reaches the eye, and the view's exposure
    FSceneConstants* Scene;
    FExposure* Exposure;

    // Where the middle of the picture looks, and the scene's depth image
    float3 Forward;
    uint Depth;

    // The way from the picture's middle to its right edge, a centimeter in front of the eye, and the image of the fog in
    // shadow; 0 for none
    float3 Right;
    uint Shafts;

    // The same to its top edge, and the view of the sky; 0 for no haze
    float3 Up;
    uint SkyView;

    // The share of light that the fog sends on, per color, and how much it takes away where it is thickest, per centimeter;
    // 0 for no fog
    float3 FogColor;
    float FogLoss;

    // How high the eye is above the thickest fog, and the height over which the fog thins to about a third, in centimeters
    float FogAbove;
    float FogHeight;

    // The nearest distance seen, in centimeters, and the table of how much light comes through the sky's air from space
    float NearClip;
    uint Transmittance;

    // The light of the meshes on the ground at noon, in lux, which at night is the moon's, and how high the eye is above the ground, in kilometers
    float3 SunLight;
    float Height;

    // The planet's radius in kilometers, 0 without a sky, and its air
    float PlanetRadius;
    float AirDensity;
    float Haze;

    // 1 when the fog's shadows are known, so it glows around the sun everywhere; 0 to glow only over the sky and far surfaces
    uint Glow;
};

[[vk::push_constant]]
ConstantBuffer<FFogConstants> Constants;

// The length of a way without end, and a kilometer, in centimeters
static const float Endless = 1e12;
static const float Kilometer = 1e5;

// The small image keeps this many centimeters over the distance: a plane's changes evenly over the picture, and numbers of
// 16 bits hold it from near to far
static const float Nearness = 10000.0;

// How many points of a way are looked up in the shadows
static const int Steps = 24;

// Above this many times the fog's height there is nearly none of it, so no point is spent there
static const float ClearAbove = 6.0;

// Where each pixel of a square of four by four starts in each step, in sixteenths
static const float Starts[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

// What the eye sees at one pixel
struct FSight
{
    // The direction of the way, of length 1, and how much farther it goes than it goes forward
    float3 Direction;
    float Stretch;

    // How far away the surface is along the way; endless where there is none
    float Distance;

    // False where the scene has no surface
    bool bSurface;

    // How fast the way rises against the fog. Without a surface it is counted from the planet's edge, or where it meets
    // the planet's ground, so from far above the fog stays on the ground
    float Rise;
};

// What the eye sees at Place, 0 to 1 over the picture, where the depth image holds Depth
FSight GetSight(float2 Place, float Depth)
{
    const float2 Corner = (Place * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Ray = Constants.Forward + Constants.Right * Corner.x + Constants.Up * Corner.y;
    FSight Sight;
    Sight.Stretch = length(Ray);
    Sight.Direction = Ray / Sight.Stretch;
    Sight.bSurface = Depth > 0.0;
    Sight.Distance = Sight.bSurface ? Constants.NearClip / Depth * Sight.Stretch : Endless;
    Sight.Rise = Sight.Direction.z;
    if (!Sight.bSurface && Constants.PlanetRadius > 0.0)
    {
        const float Over = Constants.Height / Constants.PlanetRadius;
        const float Cosine = Sight.Direction.z;
        const float Edge = HorizonCosine(Constants.PlanetRadius, Constants.Height);
        Sight.Rise = Cosine - Edge;
        if (Cosine < Edge)
        {
            // Below the planet's edge the way ends on its ground, and falls as steeply as it meets the round ground there
            Sight.Rise = -sqrt(max(Cosine * Cosine - Over * (2.0 + Over) * (1.0 - Cosine * Cosine), 1e-12));
            Sight.Distance = min(Constants.Height * Kilometer / -Sight.Rise, Endless);
        }
    }
    return Sight;
}

// The share of light that gets through the fog on the first Distance of Sight's way
float ThroughFog(FSight Sight, float Distance)
{
    return exp(-Constants.FogLoss * CrossLayer(Constants.FogAbove, Sight.Rise, Distance, Constants.FogHeight));
}

// What the small image keeps of how far away a surface of depth Depth is; past the shadows all are the same
float GetNearness(float Depth)
{
    return Nearness * max(Depth / Constants.NearClip, 1.0 / Constants.Scene.ShadowDistance);
}

// How much of the sun a shadow takes at Position: 0 where it shines, 1 in full shadow, and 0 past the shadows
float GetShade(float3 Position)
{
    FSceneConstants* Scene = Constants.Scene;
    uint Index;
    float4 Clip;
    float2 Local;
    float Edge;
    if (!SelectCascade(Scene, Position, float3(0.0), Index, Clip, Local, Edge))
    {
        return 0.0;
    }
    const FCascade Cascade = Scene.Cascades[Index];
    const float2 Place = Cascade.Tile.xy + Local * Cascade.Tile.zw;
    const float Lit = DepthMaps[NonUniformResourceIndex(Cascade.TextureIndex)].SampleCmpLevelZero(Place, Clip.z);
    const float Left = Scene.ShadowDistance - GetShadowDistance(Scene, Position);
    return (1.0 - Lit) * saturate(Left / (ShadowFade * Scene.ShadowDistance));
}

// One triangle that covers the image drawn into
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// How much of the picture is fog in shadow, along the way through the first of the four pixels that one pixel of the small
// image stands for, and the nearness of what lies behind it. Each point stands for the fog of its part of the way
[shader("fragment")]
float2 MarchMain(FScreenOutput Input) : SV_Target
{
    uint2 Size;
    DepthMaps[NonUniformResourceIndex(Constants.Depth)].GetDimensions(Size.x, Size.y);
    const uint2 Small = uint2(Input.Position.xy);
    const uint2 Pixel = min(Small * 2, Size - 1);
    const float Depth = DepthMaps[NonUniformResourceIndex(Constants.Depth)].Load(int3(int2(Pixel), 0));
    const FSight Sight = GetSight((float2(Pixel) + 0.5) / float2(Size), Depth);
    const float Behind = GetNearness(Depth);

    // The part of the way that has both fog and shadows
    float From = 0.0;
    float To = min(Sight.Distance, Constants.Scene.ShadowDistance * Sight.Stretch);
    const float Top = ClearAbove * Constants.FogHeight - Constants.FogAbove;
    if (Top < 0.0)
    {
        From = Sight.Rise < 0.0 ? min(Top / Sight.Rise, To) : To;
    }
    else if (Sight.Rise > 0.0)
    {
        To = min(To, Top / Sight.Rise);
    }
    const float ThroughFrom = ThroughFog(Sight, From);
    const float Lost = 1.0 - ThroughFog(Sight, To) / max(ThroughFrom, 1e-20);
    if (Lost < 1e-4)
    {
        return float2(0.0, Behind);
    }

    // Steps of about the same light: short near the eye in thick fog, even in thin fog
    const float Taken = min(Lost, 0.999);
    const float Start = (Starts[(Small.y % 4) * 4 + Small.x % 4] + 0.5) / 16.0;
    float Shaded = 0.0;
    float Before = From;
    float ThroughBefore = ThroughFrom;
    for (int Step = 1; Step <= Steps; ++Step)
    {
        const float Share = log(1.0 - Taken * float(Step) / float(Steps)) / log(1.0 - Taken);
        const float After = lerp(From, To, Share);
        const float ThroughAfter = ThroughFog(Sight, After);
        Shaded += (ThroughBefore - ThroughAfter) * GetShade(Sight.Direction * lerp(Before, After, Start));
        Before = After;
        ThroughBefore = ThroughAfter;
    }
    return float2(Shaded, Behind);
}

// The smaller change of the nearness, on one side of a pixel or the other: on a surface's edge, the surface's own
float GetSlope(float Back, float Here, float Front)
{
    return abs(Here - Back) < abs(Front - Here) ? Here - Back : Front - Here;
}

// The mean of four by four pixels of the marched image, which holds each start once. Only pixels of the same surface count:
// those about as near as the plane through this one
[shader("fragment")]
float2 SmoothMain(FScreenOutput Input) : SV_Target
{
    const Sampler2D Marched = Textures[NonUniformResourceIndex(Constants.Shafts)];
    uint2 Size;
    Marched.GetDimensions(Size.x, Size.y);
    const int2 Pixel = int2(Input.Position.xy);
    const int2 Last = int2(Size) - 1;
    float2 Seen[16];
    for (int Index = 0; Index < 16; ++Index)
    {
        Seen[Index] = Marched.Load(int3(clamp(Pixel + int2(Index % 4, Index / 4) - 1, int2(0), Last), 0)).rg;
    }
    const float Here = Seen[5].g;
    const float2 Slope = float2(GetSlope(Seen[4].g, Here, Seen[6].g), GetSlope(Seen[1].g, Here, Seen[9].g));
    float Sum = 0.0;
    float Count = 0.0;
    for (int Index = 0; Index < 16; ++Index)
    {
        const float Expected = Here + dot(Slope, float2(Index % 4, Index / 4) - 1.0);
        const float Weight = saturate(2.0 - abs(Seen[Index].g - Expected) / (0.05 * Here));
        Sum += Seen[Index].r * Weight;
        Count += Weight;
    }

    // The middle of the square lies half a pixel on
    return float2(Sum / max(Count, 1.0), Here + 0.5 * (Slope.x + Slope.y));
}

// How much of the picture at Place, where the depth image holds Depth, is fog in shadow: of the four nearest pixels of the
// small image, mostly those of the same surface
float ReadShafts(float2 Place, float Depth)
{
    if (Constants.Shafts == 0)
    {
        return 0.0;
    }
    const Sampler2D Shafts = Textures[NonUniformResourceIndex(Constants.Shafts)];
    uint2 Size;
    Shafts.GetDimensions(Size.x, Size.y);
    uint2 Whole;
    DepthMaps[NonUniformResourceIndex(Constants.Depth)].GetDimensions(Whole.x, Whole.y);
    const float2 Point = (Place * float2(Whole) - 1.5) * 0.5;
    const int2 Corner = int2(floor(Point));
    const float2 Share = Point - float2(Corner);
    const float Here = GetNearness(Depth);
    float Sum = 0.0;
    float Count = 0.0;
    for (int Index = 0; Index < 4; ++Index)
    {
        const int2 Offset = int2(Index & 1, Index >> 1);
        const float2 Seen = Shafts.Load(int3(clamp(Corner + Offset, int2(0), int2(Size) - 1), 0)).rg;
        const float2 Sides = lerp(1.0 - Share, Share, float2(Offset)) + 1e-3;
        const float Away = abs(Seen.g - Here) / Here + 0.02;
        const float Weight = Sides.x * Sides.y / (Away * Away);
        Sum += Seen.r * Weight;
        Count += Weight;
    }
    return Sum / Count;
}

// How much the fog in front of Sight glows around the sun. Without light shafts nothing tells whether the sun reaches that
// fog, and a glow would shine through walls, so a near surface has none. It comes back toward the end of the shadows
float GetGlow(FSight Sight)
{
    if (Constants.Glow != 0 || !Sight.bSurface)
    {
        return 1.0;
    }
    const float Far = saturate(Sight.Distance / max(Constants.Scene.ShadowDistance, 1.0));
    return Far * Far;
}

// The light that the fog sends toward the eye from Direction: Lit is the share of the picture that is fog in the sun, Fog
// the share that is any fog. Half of the sun's light counts as scattered more than once, so evenly; with less Glow, more
float3 GetFogLight(float3 Direction, float Glow, float Fog, float Lit)
{
    FSceneConstants* Scene = Constants.Scene;
    const float3 Sun = -normalize(Scene.SunDirection);
    float3 SunLight = Scene.SunLight;
    if (Constants.PlanetRadius > 0.0)
    {
        // The sun as the fog sees it: from far above, the eye can have sun while the ground has none
        const float Height = max(Constants.Height - Constants.FogAbove / Kilometer, 0.0);
        SunLight = AboveAir(Constants.SunLight) * SunFromSpace(Constants.Transmittance, Constants.PlanetRadius, Height, Sun.z);
    }
    const float Even = 1.0 / (4.0 * Pi);
    const float Share = lerp(Even, Phases(dot(Direction, Sun)).y, 0.5 * Glow);
    const float3 Around = 0.5 * (Scene.AmbientSky + Scene.AmbientGround);
    return Constants.FogColor * (SunLight * (Share * Lit) + Around * Fog);
}

// The haze of the sky in one direction
struct FHazeSight
{
    // The light of the whole way to space, and the share of light that gets through it
    float3 Sky;
    float3 Through;
};

// The haze that Sight looks through; below the planet's edge, that just above it
FHazeSight GetHaze(FSight Sight)
{
    const float Radius = Constants.PlanetRadius;
    const float3 Sun = Constants.Scene.SkySunDirection;
    FHazeSight Haze;
    Haze.Through = FromSpace(Constants.Transmittance, Radius, Constants.Height, max(Sight.Direction.z, LowestSky(Radius, Constants.Height)));
    Haze.Sky = ReadSkyAbove(Constants.SkyView, Radius, Constants.Height, Sight.Direction, Sun).rgb
               * (AboveAir(Constants.Scene.SkySunLight) / TableSun) + Constants.Scene.NightAir * (1.0 - Haze.Through);
    return Haze;
}

// The light added to the picture, and the share of the picture that stays
struct FFogOutput
{
    [[vk::location(0), vk::index(0)]]
    float4 Added : SV_Target0;
    [[vk::location(0), vk::index(1)]]
    float4 Kept : SV_Target1;
};

// Haze and fog over the picture, as exposed light. The fog stands in the haze where half of it is passed, so far fog
// fades too. A pixel counts for the exposure as a surface does, by the share of fog in it
[shader("fragment")]
FFogOutput FogMain(FScreenOutput Input)
{
    const float Depth = DepthMaps[NonUniformResourceIndex(Constants.Depth)].Load(int3(int2(Input.Position.xy), 0));
    const FSight Sight = GetSight(Input.TextureCoordinate, Depth);

    // The fog. A flat background has no light to mix with, so the fog covers it
    float Clear = 1.0;
    float3 Fog = float3(0.0);
    float Halfway = 0.0;
    if (Constants.FogLoss > 0.0)
    {
        Clear = Sight.bSurface || Constants.PlanetRadius > 0.0 ? ThroughFog(Sight, Sight.Distance) : 0.0;
        Fog = GetFogLight(Sight.Direction, GetGlow(Sight), 1.0 - Clear, max(1.0 - Clear - ReadShafts(Input.TextureCoordinate, Depth), 0.0));
        const float Passed = -log(0.5 + 0.5 * Clear) / Constants.FogLoss;
        Halfway = min(ReachInLayer(Constants.FogAbove, Sight.Rise, Passed, Constants.FogHeight), Sight.Distance);
    }

    // The haze: of the sky's light, the share of the way to space that lies in front of the surface, and of the fog
    float3 Added = Fog;
    float3 Kept = float3(Clear);
    if (Constants.SkyView != 0 && (Sight.bSurface || Clear < 1.0))
    {
        const FAir Air = { Constants.PlanetRadius, Constants.AirDensity, Constants.Haze };
        const FHazeSight Haze = GetHaze(Sight);
        const float3 Whole = max(1.0 - Haze.Through, 1e-4);
        const float3 ToFog = ThroughAir(Air, Constants.Height, Sight.Direction.z, Halfway / Kilometer);
        const float3 BeforeFog = saturate((1.0 - ToFog) / Whole);
        float3 BeforeSurface = float3(1.0);
        Kept *= 1.0 - BeforeFog;
        if (Sight.bSurface)
        {
            const float3 ToSurface = ThroughAir(Air, Constants.Height, Sight.Direction.z, Sight.Distance / Kilometer);
            BeforeSurface = saturate((1.0 - ToSurface) / Whole);
            Kept = ToSurface * Clear;
        }
        Added = Fog * ToFog + Haze.Sky * BeforeFog;
        if (Sight.bSurface)
        {
            Added += Haze.Sky * max(BeforeSurface - BeforeFog, 0.0) * Clear;
        }
    }
    FFogOutput Output;
    Output.Added = float4(min(Added * Constants.Exposure.Exposure, 60000.0), 1.0 - Clear);
    Output.Kept = float4(Kept, Clear);
    return Output;
}
