// The light of one lamp on the plane of a 2D scene, added to a picture of the light that the sprites are then drawn with

import Common;

struct FFlatLight
{
    // Where it is on the picture, in clip space without depth
    float3 Clip;

    // How far it reaches, in centimeters; 0 for the sun, which reaches everything
    float Range;

    // Its brightness in candela, or in lux for the sun, times its color and the exposure
    float3 Intensity;

    // How far in front of the plane it hangs, in centimeters
    float Height;

    // The way it shines: right and up on the plane, then off it. For the sun the way to it: right and down on the picture
    float3 Direction;

    // How far off the plane its cone starts
    float Depth;

    // The cosines of the angles from its axis inside which it shines fully, and where its light ends
    float CosInner;
    float CosOuter;

    // How wide it is, in centimeters
    float Size;

    // Where its closeness starts; NoShadows for none
    uint FirstCloseness;
};

struct FFlatLightConstants
{
    // The lights of this view. For each with shadows, how close the first thing ends in each of the Ways around it, then how close it starts: 1
    // over the distance in centimeters, 0 for nothing
    FFlatLight* Lights;
    float* Closeness;

    // How one centimeter to the right and one up on the plane move a point in clip space
    float3 Right;

    // The picture of how far what is drawn tilts, among all textures; only for FragmentOnBumps
    uint Bumps;
    float3 Up;
    float Unused;
};

[[vk::push_constant]]
ConstantBuffer<FFlatLightConstants> Constants;

static const uint NoShadows = 0xFFFFFFFF;

// As many as FFlatLights::Ways
static const uint Ways = 1024;

// How many points of the lamp each place looks at
static const int Looks = 12;

struct FFlatLightOutput
{
    float4 Position : SV_Position;

    // The place on the plane, seen from the light, in centimeters
    float2 Offset : TEXCOORD0;
    nointerpolation uint Light : LIGHT;
};

[shader("vertex")]
FFlatLightOutput VertexMain(uint Vertex : SV_VertexID, uint Instance : SV_InstanceID)
{
    const FFlatLight Light = Constants.Lights[Instance];
    FFlatLightOutput Output;
    const float2 Corner = float2(Vertex & 1, Vertex >> 1) * 2.0 - 1.0;
    Output.Offset = Corner * Light.Range;
    const float3 Clip = Light.Clip + Constants.Right * Output.Offset.x + Constants.Up * Output.Offset.y;
    Output.Position = float4(Clip.xy, 0.0, Clip.z);
    Output.Light = Instance;
    if (Light.Range == 0.0)
    {
        Output.Position = float4(Corner, 0.0, 1.0);
    }
    return Output;
}

// How close the first thing in the way numbered Way ends, or starts when First is the first of those numbers
float GetCloseness(uint First, int Way)
{
    return Constants.Closeness[First + (uint(Way) & (Ways - 1))];
}

// Whether light in the way Way gets to a place that is Close, between two of the ways that are kept: 0 or 1 along the side of a thing, and
// between them at its end
float Shows(uint First, float Way, float Close)
{
    const float Whole = floor(Way);
    const float From = GetCloseness(First, int(Whole));
    const float To = GetCloseness(First, int(Whole) + 1);
    if (min(From, To) > 0.0)
    {
        return lerp(From, To, Way - Whole) <= Close ? 1.0 : 0.0;
    }
    return lerp(From <= Close ? 1.0 : 0.0, To <= Close ? 1.0 : 0.0, Way - Whole);
}

// How close on average what ends the light before a place that is Close is, looking from Middle as far as Search to both sides; 0 for nothing
float FindMean(uint First, float Middle, float Search, float Close)
{
    float Sum = 0.0;
    float Count = 0.0;
    for (int Look = 0; Look < Looks; ++Look)
    {
        const float Found = GetCloseness(First, int(round(Middle + Search * (float(Look * 2 + 1) / float(Looks) - 1.0))));
        if (Found > Close)
        {
            Sum += Found;
            Count += 1.0;
        }
    }
    return Sum / max(Count, 1.0);
}

// How much of the lamp shows at Offset from it. What stands in the way hides more of a wide lamp the closer it is to the lamp
float GetShown(FFlatLight Light, float2 Offset)
{
    const float Distance = max(length(Offset), 1.0);
    const float Close = 1.0 / Distance;
    const float Middle = atan2(Offset.y, Offset.x) * (float(Ways) / (2.0 * Pi));
    const float Side = min(Light.Size * 0.5, Distance * 0.5) * (float(Ways) / (2.0 * Pi));
    const float Search = Side * max(1.0 / max(Light.Size, Distance * 0.1) - Close, 0.0);

    // Light ends where the first thing starts. Most places have nothing before them, and are done
    const uint Ends = Light.FirstCloseness;
    const uint Starts = Ends + Ways;
    uint First = Starts;
    float Mean = FindMean(First, Middle, Search, Close);
    if (Mean > 0.0 && Shows(Starts, Middle, Close) < 0.5 && Shows(Ends, Middle, Close) >= 0.5)
    {
        // In a solid thing, which is lit itself up to its far side
        First = Ends;
        Mean = FindMean(First, Middle, Search, Close);
    }
    if (Mean == 0.0)
    {
        return 1.0;
    }

    // Then how much of the lamp shows past it
    const float Spread = Side * max(Mean - Close, 0.0);
    float Shown = 0.0;
    for (int Look = 0; Look < Looks; ++Look)
    {
        Shown += Shows(First, Middle + Spread * (float(Look * 2 + 1) / float(Looks) - 1.0), Close);
    }
    return smoothstep(0.0, 1.0, Shown / float(Looks));
}

// How much of a light a surface gets that tilts by Tilt, as many times what a flat one gets. The light comes from the way Toward beside the
// plane, 1 long when all of it comes from the side
float GetFacing(float2 Tilt, float2 Toward)
{
    return max(sqrt(saturate(1.0 - dot(Tilt, Tilt))) + dot(Tilt, Toward), 0.0);
}

// How bright the light is at Offset from it, for each candela, where nothing stands in its way
float GetStrength(FFlatLight Light, float2 Offset)
{
    const float Distance2 = dot(Offset, Offset);
    const float Ratio = Distance2 / (Light.Range * Light.Range);
    const float Window = saturate(1.0 - Ratio * Ratio);
    const float3 Way = float3(Offset, -Light.Depth);
    const float Cosine = dot(Way, Light.Direction) / max(length(Way), 0.01);
    const float Cone = saturate((Cosine - Light.CosOuter) / (Light.CosInner - Light.CosOuter));
    return 10000.0 / (Distance2 + Light.Height * Light.Height) * (Window * Window) * (Cone * Cone);
}

// The light on flat sprites
[shader("fragment")]
float4 FragmentMain(FFlatLightOutput Input) : SV_Target
{
    const FFlatLight Light = Constants.Lights[Input.Light];
    float Strength = GetStrength(Light, Input.Offset);
    if (Strength <= 0.0)
    {
        discard;
    }
    if (Light.FirstCloseness != NoShadows)
    {
        Strength *= GetShown(Light, Input.Offset);
    }
    return float4(Light.Intensity * Strength, 0.0);
}

// The light where some sprites have bumps. An own entry, so that a scene without any pays nothing for them
[shader("fragment")]
float4 FragmentOnBumps(FFlatLightOutput Input) : SV_Target
{
    const FFlatLight Light = Constants.Lights[Input.Light];

    // How one pixel to the right and one down move the place on the plane
    const float2 AcrossX = ddx(Input.Offset);
    const float2 AcrossY = ddy(Input.Offset);
    const float2 Tilt = Textures[Constants.Bumps].Load(int3(int2(Input.Position.xy), 0)).rg;
    if (Light.Range == 0.0)
    {
        return float4(Light.Intensity * GetFacing(Tilt, Light.Direction.xy), 0.0);
    }
    const float2 OnPlane = AcrossX * Tilt.x + AcrossY * Tilt.y;
    const float2 Turned = OnPlane * (length(Tilt) / max(length(OnPlane), 1.0e-6));
    const float2 Toward = -Input.Offset / sqrt(dot(Input.Offset, Input.Offset) + Light.Height * Light.Height);
    float Strength = GetStrength(Light, Input.Offset) * GetFacing(Turned, Toward);
    if (Strength <= 0.0)
    {
        discard;
    }
    if (Light.FirstCloseness != NoShadows)
    {
        Strength *= GetShown(Light, Input.Offset);
    }
    return float4(Light.Intensity * Strength, 0.0);
}

// How thick the fog is at each height, as a share of where it is thickest, in the last value of the picture. Offset counts from the height where
// it starts to thin out, and Height says how fast it does
[shader("fragment")]
float4 FragmentFog(FFlatLightOutput Input) : SV_Target
{
    return float4(0.0, 0.0, 0.0, exp(-max(Input.Offset.y, 0.0) / Constants.Lights[Input.Light].Height));
}
