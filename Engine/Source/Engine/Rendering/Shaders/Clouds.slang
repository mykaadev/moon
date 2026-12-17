// One layer of clouds around the planet; lengths in kilometers
module Clouds;

import Common;

public struct FClouds
{
    // Toward the light the clouds get, the sun's or the moon's
    public float3 Sun;
    public uint Moonlight;

    // That light on the ground at noon, in lux, and the share of sky the clouds cover
    public float3 SunLight;
    public float Coverage;

    // Where the eye is over the images of the noise, and where the middle of the shadow's image is
    public float2 Place;
    public float2 ShadowMiddle;

    // How high above the ground the layer starts and how high it is
    public float Bottom;
    public float Thickness;
    public float Density;
    public float Size;

    // The sideways lean of a ray toward the mesh light, and the eye height
    public float2 Lean;
    public float EyeHeight;
    public float MeanLight;

    // The images of the noise, and of the light that comes through the layer; 0 for no shadow
    public uint Weather;
    public uint Shape;
    public uint Detail;
    public uint Shadow;

    // The cloud image, the ground light table, and how much the shadow image counts
    public uint Image;
    public uint GroundLight;
    public float ShadowShare;
    uint Unused0;

    // Where the eye is over the image of the regions, from 0 to 1
    public float2 Region;
    uint Unused1;
    uint Unused2;
};

// How wide the shadow image is in kilometers, and where it starts to fade
public static const float ShadowWidth = 20.0;
static const float ShadowReach = 7.5;
static const float ShadowEdge = 1.5;

// How much light a cloud takes away where it is thickest, per kilometer
public static const float CloudLoss = 80.0;

// After how many kilometers the images repeat, for clouds of size 1
static const float RegionRepeats = 5200.0;
static const float WeatherRepeats = 160.0;
static const float ShapeRepeats = 5.0;
static const float DetailRepeats = 0.5;

// How many texels the two volumes have to each side
public static const uint ShapeSize = 64;
public static const uint DetailSize = 32;

// The mean of the shape's volume
static const float MeanShape = 0.49;

// The distances in kilometers where the shape images read sharp and blurred, for size 1
static const float SharpTo = 50.0;
static const float BlurredFrom = 350.0;
static const float FrayedTo = 40.0;

static const float CentimetersPerKilometer = 1e5;

// A volume lies flat in an image: this many layer squares stand side by side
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

// What a volume holds at Place, which repeats after 1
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

// How thick the clouds are at Place; 0 for clear air, bFine frays their edges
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

// The share of light that gets through Depth of cloud toward the ground
public float ThroughLayer(float Depth)
{
    return 1.0 / (1.0 + 0.11 * Depth);
}

// How much of the meshes' light the clouds let through to Position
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
