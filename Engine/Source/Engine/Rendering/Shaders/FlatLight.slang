// The light of one lamp on the plane of a 2D scene, added to a picture of the light that the sprites are then drawn with

import Common;

struct FFlatLight
{
    // Where it is on the picture, in clip space without depth
    float3 Clip;

    // How far it reaches, in centimeters
    float Range;

    // Its brightness in candela, times its color and the exposure
    float3 Intensity;

    // How far in front of the plane it hangs, in centimeters
    float Height;

    // The way it shines: right and up on the plane, then off it
    float3 Direction;

    // How far off the plane its cone starts
    float Depth;

    // The cosines of the angles from its axis inside which it shines fully, and where its light ends
    float CosInner;
    float CosOuter;

    // How wide it is, in centimeters
    float Size;

    // Where its distances start; NoShadows for none
    uint FirstDistance;
};

struct FFlatLightConstants
{
    // The lights of this view, and how far each of those with shadows shines in each of the Ways around it
    FFlatLight* Lights;
    float* Distances;

    // How one centimeter to the right and one up on the plane move a point in clip space
    float3 Right;
    float Unused;
    float3 Up;
    float AlsoUnused;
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
    Output.Offset = (float2(Vertex & 1, Vertex >> 1) * 2.0 - 1.0) * Light.Range;
    const float3 Clip = Light.Clip + Constants.Right * Output.Offset.x + Constants.Up * Output.Offset.y;
    Output.Position = float4(Clip.xy, 0.0, Clip.z);
    Output.Light = Instance;
    return Output;
}

// How far the light shines in the way numbered Way
float GetDistance(uint First, int Way)
{
    return Constants.Distances[First + (uint(Way) & (Ways - 1))];
}

// How much of the lamp shows at Distance from it in the way Way, between two of the ways that are kept
float Shows(uint First, float Way, float Distance)
{
    const float Whole = floor(Way);
    const float From = GetDistance(First, int(Whole)) >= Distance ? 1.0 : 0.0;
    const float To = GetDistance(First, int(Whole) + 1) >= Distance ? 1.0 : 0.0;
    return lerp(From, To, Way - Whole);
}

// How much of the lamp shows at Offset from it. What stands in the way hides more of a wide lamp the closer it is to the lamp
float GetShown(FFlatLight Light, float2 Offset)
{
    const float Distance = max(length(Offset), 1.0);
    const float Middle = atan2(Offset.y, Offset.x) * (float(Ways) / (2.0 * Pi));
    const float Side = min(Light.Size * 0.5, Distance * 0.5) * (float(Ways) / (2.0 * Pi));

    // How far away on average what stands in the way is
    const float Closest = max(Light.Size, Distance * 0.1);
    const float Search = Side * max(1.0 / Closest - 1.0 / Distance, 0.0);
    float Sum = 0.0;
    float Count = 0.0;
    for (int Look = 0; Look < Looks; ++Look)
    {
        const float Found = GetDistance(Light.FirstDistance, int(round(Middle + Search * (float(Look * 2 + 1) / float(Looks) - 1.0))));
        if (Found < Distance)
        {
            Sum += Found;
            Count += 1.0;
        }
    }
    if (Count == 0.0)
    {
        return 1.0;
    }

    // Then how much of the lamp shows past it
    const float Spread = Side * max(Count / max(Sum, 1.0) - 1.0 / Distance, 0.0);
    float Shown = 0.0;
    for (int Look = 0; Look < Looks; ++Look)
    {
        Shown += Shows(Light.FirstDistance, Middle + Spread * (float(Look * 2 + 1) / float(Looks) - 1.0), Distance);
    }
    return smoothstep(0.0, 1.0, Shown / float(Looks));
}

[shader("fragment")]
float4 FragmentMain(FFlatLightOutput Input) : SV_Target
{
    const FFlatLight Light = Constants.Lights[Input.Light];
    const float Distance2 = dot(Input.Offset, Input.Offset);
    const float Ratio = Distance2 / (Light.Range * Light.Range);
    const float Window = saturate(1.0 - Ratio * Ratio);
    const float3 Way = float3(Input.Offset, -Light.Depth);
    const float Cosine = dot(Way, Light.Direction) / max(length(Way), 0.01);
    const float Cone = saturate((Cosine - Light.CosOuter) / (Light.CosInner - Light.CosOuter));
    float Strength = 10000.0 / (Distance2 + Light.Height * Light.Height) * (Window * Window) * (Cone * Cone);
    if (Strength <= 0.0)
    {
        discard;
    }
    if (Light.FirstDistance != NoShadows)
    {
        Strength *= GetShown(Light, Input.Offset);
    }
    return float4(Light.Intensity * Strength, 0.0);
}
