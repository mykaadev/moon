// One layer of clouds around the planet: how much cloud there is at a place, and how much of the sun's light the layer lets
// through to what lies below it. Lengths are in kilometers
//
//     const float Cloud = GetCloud(Scene.Clouds, Place, Up, 1.0);
//     const float Lit = GetCloudShadow(Scene.Clouds, Position);
module Clouds;

import Common;

public struct FClouds
{
    // Toward the light that the clouds get, which is the sun's for as long as it reaches them, and 1 when that is the moon
    public float3 Sun;
    public uint Moonlight;

    // That light on the ground at noon, in lux, and how much of the sky the clouds cover; 0 for no clouds
    public float3 SunLight;
    public float Coverage;

    // Where the eye is over the images of the noise, and where the middle of the shadow's image is
    public float2 Place;
    public float2 ShadowMiddle;

    // How high above the ground the layer starts, how high it is, how thick its clouds are and how large
    public float Bottom;
    public float Thickness;
    public float Density;
    public float Size;

    // How far a ray toward the light of the meshes moves sideways as it rises by 1, how high the eye is above the ground,
    // and the mean share of light that comes through the layer, where the image does not say it
    public float2 Lean;
    public float EyeHeight;
    public float MeanLight;

    // The images of the noise, and of the light that comes through the layer; 0 for no shadow
    public uint Weather;
    public uint Shape;
    public uint Detail;
    public uint Shadow;

    // The clouds of the view, 0 for none, the table of the light that the ground gets from the sky, and how much the
    // shadow's image counts: all of it from a high sun, nothing from a low one
    public uint Image;
    public uint GroundLight;
    public float ShadowShare;
    uint Unused0;

    // Where the eye is over the image of the regions, from 0 to 1
    public float2 Region;
    uint Unused1;
    uint Unused2;
};

// How many kilometers the image of the shadow is wide, how far from the eye it starts to fade, and over how much
public static const float ShadowWidth = 20.0;
static const float ShadowReach = 7.5;
static const float ShadowEdge = 1.5;

// How much light a cloud takes away where it is thickest, per kilometer
public static const float CloudLoss = 80.0;

// After how many kilometers the images repeat, for clouds of size 1. The last two fit into the weather a whole number of times.
// The regions are the weather again, much larger
static const float RegionRepeats = 5200.0;
static const float WeatherRepeats = 160.0;
static const float ShapeRepeats = 5.0;
static const float DetailRepeats = 0.5;

// How many texels the two volumes have to each side
public static const uint ShapeSize = 64;
public static const uint DetailSize = 32;

// The mean of the shape's volume
static const float MeanShape = 0.49;

// The images of the clouds' shapes are read as they are this far from the eye, and as their mean from the second distance
// on, in kilometers for clouds of size 1. There the regions count most: near, a coverage covers as much as it says. Their
// edges are frayed up to the third
static const float SharpTo = 50.0;
static const float BlurredFrom = 350.0;
static const float FrayedTo = 40.0;

static const float CentimetersPerKilometer = 1e5;

// A volume lies flat in an image: a square of layers, each with an edge of one texel from its other side. This many stand
// side by side
uint GetVolumeAcross(uint Size)
{
    return Size == ShapeSize ? 8 : 6;
}

// The place from 0 to 1 that the pixel at Pixel of the image of a volume holds
public float3 FromVolumePixel(float2 Pixel, uint Size)
{
    const uint2 Layer = uint2(Pixel) / (Size + 2);
    const float2 Local = Pixel - float2(Layer * (Size + 2)) - 1.0;
    return float3(frac(Local / float(Size) + 1.0), (float(Layer.y * GetVolumeAcross(Size) + Layer.x) + 0.5) / float(Size));
}

// What a volume holds at Place, which repeats after 1. The image has a layer in red and the next in green, so one read
// gives both
float ReadVolume(uint Table, uint Size, float3 Place)
{
    const uint Across = GetVolumeAcross(Size);
    const float3 Part = frac(Place);
    const float Layer = Part.z * float(Size) - 0.5;
    const float Lower = floor(Layer);
    const uint Index = uint(int(Lower) + int(Size)) % Size;
    const float2 Corner = float2(Index % Across, Index / Across) * float(Size + 2) + 1.0 + Part.xy * float(Size);
    const float2 Both = Textures[NonUniformResourceIndex(Table)].SampleLevel(Corner / float(Across * (Size + 2)), 0.0).rg;
    return lerp(Both.x, Both.y, Layer - Lower);
}

// How far Value is on the way from From to To, from 0 to 1
float GetShare(float Value, float From, float To)
{
    return saturate((Value - From) / (To - From));
}

// How thick the clouds are at Place, counted from the eye over the ground, at the share Up of the layer's height: 0 for clear
// air, the density where they are thickest. The eye is Distance away; with bFine their edges are frayed
public float GetCloud(FClouds Clouds, float2 Place, float Up, float Distance, bool bFine)
{
    if (Up <= 0.0 || Up >= 1.0)
    {
        return 0.0;
    }

    // Where there are clouds. From far away, more in some regions than in others, so no pattern shows
    const float Sharp = saturate((BlurredFrom * Clouds.Size - Distance) / ((BlurredFrom - SharpTo) * Clouds.Size));
    const float2 Over = (Clouds.Place + Place) / Clouds.Size;
    const float Region = WrappedTextures[NonUniformResourceIndex(Clouds.Weather)].SampleLevel(Clouds.Region + Place / (RegionRepeats * Clouds.Size), 0.0).r - 0.5;
    const float2 Weather = WrappedTextures[NonUniformResourceIndex(Clouds.Weather)].SampleLevel(Over / WeatherRepeats, 0.0).rg;
    const float Coverage = Clouds.Coverage;
    const float More = lerp(3.6, 0.4, Sharp) * Coverage * (1.0 - Coverage) * Region;
    const float Cover = saturate((Weather.x + More - 1.0 + Coverage) / 0.4 + lerp(0.45, 1.0, Coverage) * min(Coverage * 8.0, 1.0));
    if (Cover <= 0.0)
    {
        return 0.0;
    }

    // A flat base and a round top, higher where there is more cloud
    const float Top = lerp(0.25, 1.0, Cover * (0.4 + 0.6 * Weather.y));
    const float Profile = GetShare(Up, 0.0, 0.07) * GetShare(Up, Top, Top * 0.45);
    if (Profile <= 0.0)
    {
        return 0.0;
    }

    // The heaps
    const float Height = Up * Clouds.Thickness / Clouds.Size;
    const float Shape = Sharp > 0.0 ? lerp(MeanShape, ReadVolume(Clouds.Shape, ShapeSize, float3(Over, Height) / ShapeRepeats), Sharp) : MeanShape;
    float Cloud = GetShare(Shape, 1.0 - Cover * Profile, 1.0);

    // Their edges, frayed below and round above
    const float Fine = bFine ? saturate(1.0 - Distance / (FrayedTo * Clouds.Size)) : 0.0;
    if (Cloud > 0.0 && Fine > 0.0)
    {
        const float Detail = ReadVolume(Clouds.Detail, DetailSize, float3(Over, Height) / DetailRepeats);
        const float Fray = lerp(1.0 - Detail, Detail, GetShare(Up, 0.1, 0.4)) * 0.5 * Fine;
        Cloud = GetShare(Cloud, Fray * (1.0 - 0.5 * Cloud), 1.0);
    }
    return Cloud * Clouds.Density;
}

// The share of light that gets through Depth of cloud toward the ground, with the light that the cloud scatters on down
public float ThroughLayer(float Depth)
{
    return 1.0 / (1.0 + 0.11 * Depth);
}

// How much of the light of the meshes the clouds let through to Position, in centimeters from the eye
public float GetCloudShadow(FClouds Clouds, float3 Position)
{
    if (Clouds.Shadow == 0)
    {
        return 1.0;
    }
    const float3 Away = Position / CentimetersPerKilometer;
    const float Height = Clouds.EyeHeight + Away.z;
    const float Up = saturate((Height - Clouds.Bottom) / Clouds.Thickness);
    if (Up >= 1.0)
    {
        return 1.0;
    }

    // The image is read where the ray toward the light meets the bottom of the layer, and has an end
    const float2 Along = abs(Away.xy - Clouds.Lean * Away.z);
    const float Known = Clouds.ShadowShare * saturate((ShadowReach + ShadowEdge - max(Along.x, Along.y)) / ShadowEdge);
    float Light = Clouds.MeanLight;
    if (Known > 0.0)
    {
        const float2 Place = Clouds.Place + Away.xy + Clouds.Lean * (Clouds.Bottom - Height) - Clouds.ShadowMiddle;
        const float Seen = Textures[NonUniformResourceIndex(Clouds.Shadow)].SampleLevel(Place / ShadowWidth + 0.5, 0.0).r;
        Light = lerp(Light, Seen, Known);
    }

    // Inside the layer, only the clouds above count
    return Light / (Light + (1.0 - Light) * (1.0 - Up));
}
