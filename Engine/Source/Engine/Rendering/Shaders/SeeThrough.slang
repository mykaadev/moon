// Water and glass, drawn over everything solid: what shows through them and what they mirror

import Atmosphere;
import Clouds;
import Common;
import Instance;
import Lighting;
import MeshSurface;
import Noise;

// After so many seconds the time starts again, so every wave turns a whole number of times meanwhile
static const float TimeAround = 4096.0;

// How many sizes of waves there are, and how much shorter and lower each is than the one before
static const uint WaveCount = 14;
static const float WaveShorter = 0.79;
static const float WaveLower = 0.80;

// How far apart the ways of two waves are, so that no two go alike, in radians
static const float WaveTurn = 2.399963;

// The pull of the Earth, in centimeters per second squared, which says how fast waves go
static const float Gravity = 981.0;

// The share of light that water and glass mirror head on
static const float WaterMirrors = 0.02;
static const float GlassMirrors = 0.04;

// How many steps look for what a surface mirrors, and how far they go, in centimeters
static const uint MirrorSteps = 28;
static const float MirrorReach = 60000.0;

// How rough a surface may be to mirror the picture
static const float RoughestMirror = 0.35;

// The distance of what lies behind where there is nothing, in centimeters
static const float Endless = 1.0e7;

// The waves at a point
struct FWaves
{
    // How fast they rise along X and Y
    float2 Slope;

    // How high they are, from -1 to 1
    float Height;

    // How much their slopes vary inside a pixel, which looks rough
    float Spread;
};

// The waves of Material at Place, in centimeters; it flows along Y, and a pixel is Pixel centimeters wide
FWaves GetWaves(FMaterial Material, float2 Place, float Pixel, float Time)
{
    FWaves Waves;
    Waves.Slope = 0.0;
    Waves.Height = 0.0;
    Waves.Spread = 0.0;
    float Length = Material.WaveLength;
    float High = 1.0;
    float Whole = 0.0;
    for (uint Index = 0; Index < WaveCount; ++Index)
    {
        const float Turn = float(Index) * WaveTurn + 0.4;
        const float2 Way = float2(cos(Turn), sin(Turn));
        const float Often = 2.0 * Pi / Length;

        // It goes by itself, and with the flow. A whole number of turns brings it back when the time starts again
        const float Speed = sqrt(Gravity * Often) + Often * Way.y * Material.Flow;
        const float Turns = round(Speed * TimeAround / (2.0 * Pi)) * (2.0 * Pi / TimeAround);
        const float Phase = dot(Way, Place) * Often - Turns * Time + float(Index) * 1.7;

        // Narrow crests and wide hollows. What is finer than a pixel only makes the surface rough
        const float Crest = exp(sin(Phase) - 1.0);
        const float Shown = saturate(Length / max(Pixel, 1e-3) * 0.5 - 1.0);
        const float Steep = High * Often;
        Waves.Slope += Way * (Crest * cos(Phase) * Steep * Shown);
        Waves.Height += (Crest * 2.0 - 1.0) * High * Shown;
        Waves.Spread += (1.0 - Shown) * Steep * Steep * 0.1;
        Whole += High;
        Length *= WaveShorter;
        High *= WaveLower;
    }
    const float Scale = Material.WaveHeight / Whole;
    Waves.Slope *= Scale;
    Waves.Height /= Whole;
    Waves.Spread *= Scale * Scale;
    return Waves;
}

// The light of the sky from Direction, in nits
float3 GetSkyLight(FSceneConstants* Scene, float3 Direction)
{
    if (Scene.SkyView == 0)
    {
        return AmbientFrom(Scene, Direction, 4.0);
    }
    const float3 Seen = ReadSkyAbove(Scene.SkyView, Scene.SkyRadius, Scene.SkyHeight, Direction, Scene.SkySunDirection).rgb;
    return Seen * (AboveAir(Scene.SkySunLight) / TableSun) + Scene.NightAir;
}

// The depth of what lies behind Place of the picture, from 0 to 1 across and down
float ReadBehind(FSceneConstants* Scene, float2 Place)
{
    const int2 Pixel = int2(clamp(Place * Scene.PictureSize, float2(0.0), Scene.PictureSize - 1.0));
    return DepthMaps[NonUniformResourceIndex(Scene.BehindDepth)].Load(int3(Pixel, 0));
}

// How far along the view what lies behind Place of the picture is, from 0 to 1 across and down
float GetBehind(FSceneConstants* Scene, float2 Place)
{
    const float Depth = ReadBehind(Scene, Place);
    return Depth > 0.0 ? min(Scene.NearClip / Depth, Endless) : Endless;
}

// Position on the picture, from 0 to 1 across and down, and how far along the view it is; at most 0 behind the eye
float3 ToPicture(FSceneConstants* Scene, float3 Position)
{
    const float4 Clip = Transform(Scene.ViewProjection, float4(Position, 1.0));
    return float3(Clip.xy / max(Clip.w, 1e-3) * 0.5 + 0.5, Clip.w);
}

// A number from 0 to 1 for each pixel that changes from frame to frame of a smoothed view
float GetGrain(FSceneConstants* Scene, float2 Pixel)
{
    const float Frame = any(Scene.Shift != 0.0) ? float(Draw.Frame % 64) * 5.588238 : 0.0;
    return frac(52.9829189 * frac(dot(Pixel + Frame, float2(0.06711056, 0.00583715))));
}

// What the picture shows from Position in Direction, exposed; its alpha is how sure that is, 0 for nothing found
float4 FindMirrored(FSceneConstants* Scene, float3 Position, float3 Direction, float2 Pixel)
{
    const float First = max(length(Position) * 0.01, 5.0);
    const float Growth = pow(MirrorReach / First, 1.0 / float(MirrorSteps));
    float Before = 0.0;
    float Along = First * lerp(0.5, 1.5, GetGrain(Scene, Pixel));
    for (uint Step = 0; Step < MirrorSteps; ++Step)
    {
        const float3 Seen = ToPicture(Scene, Position + Direction * Along);
        if (Seen.z <= Scene.NearClip || any(Seen.xy < 0.0) || any(Seen.xy > 1.0))
        {
            return 0.0;
        }
        const float Inside = Seen.z - GetBehind(Scene, Seen.xy);
        if (Inside > 0.0)
        {
            // Between the last two steps; halved until it is found
            float Near = Before;
            float Far = Along;
            float3 Hit = Seen;
            for (uint Half = 0; Half < 6; ++Half)
            {
                const float Middle = (Near + Far) * 0.5;
                Hit = ToPicture(Scene, Position + Direction * Middle);
                if (Hit.z > GetBehind(Scene, Hit.xy))
                {
                    Far = Middle;
                }
                else
                {
                    Near = Middle;
                }
            }

            // A ray that went behind something thin met nothing
            const float Over = abs(Hit.z - GetBehind(Scene, Hit.xy));
            if (Over < max((Along - Before) * 0.35, Hit.z * 0.01))
            {
                const float2 Edge = saturate((0.5 - abs(Hit.xy - 0.5)) * 8.0);
                const float3 Light = Textures[NonUniformResourceIndex(Scene.BehindLight)].SampleLevel(Hit.xy, 0.0).rgb;
                return float4(Light, Edge.x * Edge.y);
            }
        }
        Before = Along;
        Along *= Growth;
    }
    return 0.0;
}

// The light that Surface mirrors toward the eye before the share it mirrors is taken, exposed
float3 GetMirrored(FSceneConstants* Scene, FSurface Surface, float3 ToEye, float2 Pixel)
{
    // A tilt may not send it into the surface
    float3 Direction = reflect(-ToEye, Surface.Normal);
    Direction += Surface.VertexNormal * max(0.02 - dot(Direction, Surface.VertexNormal), 0.0) * 2.0;
    Direction = normalize(Direction);
    const float3 Sky = GetSkyLight(Scene, Direction) * Draw.Exposure.Exposure;
    if (Scene.BehindDepth == 0 || Surface.Roughness > RoughestMirror || Scene.Orthographic != 0)
    {
        return Sky;
    }
    const float4 Found = FindMirrored(Scene, Surface.Position, Direction, Pixel);
    return lerp(Sky, Found.rgb, Found.a * saturate((RoughestMirror - Surface.Roughness) * 10.0));
}

// The share of light that a surface mirrors at NdotV, which mirrors Least of it head on
float GetMirrorShare(float Least, float NdotV, float Roughness)
{
    return Least + (max(1.0 - Roughness, Least) - Least) * pow(1.0 - NdotV, 5.0);
}

// What lies behind a point of water
struct FBehind
{
    // Its light, exposed, and how much water is in between, in centimeters
    float3 Light;
    float Thick;
};

// What lies behind Surface, seen bent by its waves
FBehind GetBehindWater(FSceneConstants* Scene, FSurface Surface, float2 Place, float Along, float3 ToEye)
{
    FBehind Behind;
    const Sampler2D Light = Textures[NonUniformResourceIndex(Scene.BehindLight)];
    Behind.Light = Light.SampleLevel(Place, 0.0).rgb;
    if (Scene.Orthographic != 0)
    {
        // Depth goes evenly there
        const float3 Deeper = float3(Scene.ViewProjection[0].z, Scene.ViewProjection[1].z, Scene.ViewProjection[2].z);
        const float Seen = ReadBehind(Scene, Place);
        const float Own = Transform(Scene.ViewProjection, float4(Surface.Position, 1.0)).z;
        Behind.Thick = max((Seen - Own) / dot(Deeper, Scene.ViewForward), 0.0);
        return Behind;
    }
    const float Away = length(Surface.Position) / Along;
    Behind.Thick = max(GetBehind(Scene, Place) - Along, 0.0) * Away;

    // Where the bent look meets the ground, but not something in front of the water
    static const float Bends = 0.4;
    static const float FarthestBent = 400.0;
    const float Far = min(Behind.Thick, FarthestBent);
    const float3 Met = Surface.Position - ToEye * Far - (Surface.Normal - Surface.VertexNormal) * (Far * Bends);
    const float2 Bent = ToPicture(Scene, Met).xy;
    const float Ground = GetBehind(Scene, Bent);
    if (all(Bent > 0.0) && all(Bent < 1.0) && Ground > Along)
    {
        Behind.Light = Light.SampleLevel(Bent, 0.0).rgb;
        Behind.Thick = (Ground - Along) * Away;
    }
    return Behind;
}

// How much foam lies on water that is Deep centimeters deep at Place, in centimeters
float GetFoam(FMaterial Material, FWaves Waves, float2 Place, float Deep, float Level, float Time)
{
    if (Material.Foam <= 0.0)
    {
        return 0.0;
    }
    const float Falls = smoothstep(0.25, 0.75, 1.0 - Level);
    const float Shore = saturate(1.0 - Deep / Material.Foam);
    const float Most = max(Falls, Shore);
    if (Most <= 0.0)
    {
        return 0.0;
    }

    // Lumps drawn out along the flow, that go with it
    const float2 Moved = Place - float2(0.0, Material.Flow * Time);
    const float Lumps = Layers(float3(Moved * float2(0.03, 0.03 / (1.0 + 3.0 * Falls)), Time * 0.3), 4);
    return smoothstep(1.0 - Most, 1.25 - Most * 0.6, Lumps + Waves.Height * 0.15) * saturate(Most * 2.0);
}

// The light of water at Input's pixel, over what lies behind it
public float4 LitWater(FSurfacePoint Input, FSurfaceChange Change, bool bFrontFace)
{
    static const float Meter = 100.0;
    FSceneConstants* Scene = Draw.Scene;
    const FMaterial Material = Draw.Materials[Draw.Sections[Input.Section].Material];
    FSurface Surface = EvaluateSurface(Input, Change, bFrontFace, false);

    // Water that flows has its waves along its texture, which is in meters; still water has them where it is
    const bool bFlows = Material.Flow != 0.0;
    float2 Place = Draw.Eye.xy + Surface.Position.xy;
    float2 AcrossX = Change.PositionAcrossX.xy;
    float2 AcrossY = Change.PositionAcrossY.xy;
    if (bFlows)
    {
        Place = Input.TextureCoordinate * Meter;
        AcrossX = Change.CoordinateAcrossX * Meter;
        AcrossY = Change.CoordinateAcrossY * Meter;
    }

    // The waves tilt it. Those too fine to see make it rough
    const FWaves Waves = GetWaves(Material, Place, max(length(AcrossX), length(AcrossY)), Scene.Time);
    if (bFlows)
    {
        const float2 Tilt = float2(-Waves.Slope.x, Waves.Slope.y) / sqrt(1.0 + dot(Waves.Slope, Waves.Slope));
        Surface.Normal = TiltedNormal(Surface.Normal, Change.PositionAcrossX, Change.PositionAcrossY, AcrossX, AcrossY, Tilt);
    }
    else
    {
        const float3 Slope = float3(Waves.Slope, 0.0);
        Surface.Normal = normalize(Surface.Normal - (Slope - Surface.Normal * dot(Slope, Surface.Normal)));
    }
    Surface.Roughness = clamp(sqrt(Surface.Roughness * Surface.Roughness + sqrt(Waves.Spread)), 0.03, 0.6);

    const float3 ToEye = Scene.Orthographic != 0 ? -Scene.ViewForward : normalize(-Surface.Position);
    const float NdotV = max(dot(Surface.Normal, ToEye), 1e-3);
    const float3 OnPicture = ToPicture(Scene, Surface.Position);
    const FBehind Behind = GetBehindWater(Scene, Surface, OnPicture.xy, OnPicture.z, ToEye);
    const float Deep = Behind.Thick * abs(dot(ToEye, Surface.VertexNormal));

    // The ground's light, dimmed on its way up, most in the colors that the water itself lacks
    const float3 Color = Surface.BaseColor;
    const float3 Lacks = 1.0 - Color / max(max(Color.r, max(Color.g, Color.b)), 1e-3);
    const float3 Through = exp(-Behind.Thick * (0.8 + 2.2 * Lacks) / Material.Clearness);
    const float3 ToSun = -normalize(Scene.SunDirection);
    const float SunRise = saturate(dot(Surface.VertexNormal, ToSun));
    float Lit = 0.0;
    if (SunRise > 0.0)
    {
        Lit = SunRise * SunShadow(Scene, Surface.Position, Surface.VertexNormal, SunRise, Surface.Stray)
              * GetCloudShadow(Scene.Clouds, Surface.Position - Scene.Eye);
    }
    const float3 Falling = Scene.SunLight * (Lit / Pi) + AmbientFrom(Scene, Surface.VertexNormal, 1.0);
    const float3 Body = Color * Falling * (1.0 - Through) * Draw.Exposure.Exposure;

    // What it mirrors: the picture, the sky, and the sun and the lamps as glints
    const float Mirrors = GetMirrorShare(WaterMirrors, NdotV, Surface.Roughness);
    const float3 Mirrored = GetMirrored(Scene, Surface, ToEye, Input.Pixel);
    FSurface Glints = Surface;
    Glints.BaseColor = 0.0;
    Glints.Metallic = 0.0;
    Glints.Occlusion = 0.0;
    const float3 Glint = ShadeSurface(Glints, Scene) * Draw.Exposure.Exposure;
    float3 Light = lerp(Behind.Light * Through + Body, Mirrored, Mirrors) + Glint;

    const float Foam = GetFoam(Material, Waves, Place, Deep, saturate(abs(Surface.VertexNormal.z)), Scene.Time);
    if (Foam > 0.0)
    {
        Light = lerp(Light, Falling * (0.75 * Draw.Exposure.Exposure), Foam);
    }

    // A thin edge fades into the ground, so the shore has no hard line
    static const float FadesBelow = 3.0;
    const float3 Straight = Textures[NonUniformResourceIndex(Scene.BehindLight)].SampleLevel(OnPicture.xy, 0.0).rgb;
    return float4(lerp(Straight, Light, saturate(Deep / FadesBelow)), 1.0);
}

// What glass adds to the picture, and how much of what is there it keeps
public struct FGlassLight
{
    public float3 Added;
    public float3 Kept;
};

// The light of glass at Input's pixel
public FGlassLight LitGlass(FSurfacePoint Input, FSurfaceChange Change, bool bFrontFace)
{
    FSceneConstants* Scene = Draw.Scene;
    FSurface Surface = EvaluateSurface(Input, Change, bFrontFace, false);
    const float Opacity = saturate(GetOpacity(Input, Change));
    const float3 ToEye = Scene.Orthographic != 0 ? -Scene.ViewForward : normalize(-Surface.Position);
    const float NdotV = max(dot(Surface.Normal, ToEye), 1e-3);
    const float Mirrors = GetMirrorShare(GlassMirrors, NdotV, Surface.Roughness);
    const float3 Mirrored = GetMirrored(Scene, Surface, ToEye, Input.Pixel);
    const float3 Tint = Surface.BaseColor;
    const float3 Even = Tint * AmbientFrom(Scene, Surface.Normal, 1.0) * (Opacity * (1.0 - Surface.Metallic));
    Surface.BaseColor *= Opacity;
    Surface.Occlusion = 0.0;
    FGlassLight Light;
    Light.Added = (ShadeSurface(Surface, Scene) + Even) * Draw.Exposure.Exposure + Mirrored * Mirrors;
    Light.Kept = Tint * ((1.0 - Opacity) * (1.0 - Mirrors));
    if (Scene.FogLoss > 0.0 && Scene.Orthographic == 0)
    {
        // The picture has its fog already: that in front of the glass stays whole, and lies over the glass too
        const float Away = length(Surface.Position);
        const float Clear = exp(-Scene.FogLoss * CrossLayer(Scene.FogAbove, -ToEye.z, Away, Scene.FogHeight));
        const float3 Around = 0.5 * (Scene.AmbientSky.rgb + Scene.AmbientGround.rgb) + Scene.SunLight.rgb / (4.0 * Pi);
        const float3 Fog = Scene.FogColor * Around * ((1.0 - Clear) * Draw.Exposure.Exposure);
        Light.Added = Light.Added * Clear + Fog * (1.0 - Light.Kept);
    }
    return Light;
}
