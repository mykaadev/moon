// The air around a planet: how it scatters and takes away sunlight, how far a line of sight goes through
// it, and where the tables of the sky keep each height and direction. Lengths are in kilometers, heights
// are counted from the ground, and an angle is given by its cosine from straight up. After Sebastien
// Hillaire, "A Scalable and Production Ready Sky and Atmosphere Rendering Technique" (2020)
module Atmosphere;

import Common;

// The air of one planet
public struct FAir
{
    // The planet's radius
    public float PlanetRadius;

    // How much air there is, and how much dust and water it carries, as times the Earth's in very clean air
    public float Density;
    public float Haze;
};

// What the air does to light at one height, per kilometer
public struct FMedium
{
    // How much the air itself scatters, and how much its haze does
    public float3 Rayleigh;
    public float Mie;

    // How much is lost, scattered or taken
    public float3 Extinction;
};

// Where the air ends
public static const float AirHeight = 100.0;

// The least height of an eye: nearer the ground, a single number has no detail left for the horizon
public static const float LeastHeight = 0.005;

// Half the width of the sun, in radians
public static const float SunRadius = 0.00465;

// The tables hold the light of a sun this bright, in lux, which fits their numbers from noon to late dusk
public static const float TableSun = 10000.0;

// The width and height of each table, in texels
public static const float2 TransmittanceSize = float2(256.0, 64.0);
public static const float2 ScatteringSize = float2(32.0, 32.0);
public static const float GroundLightSize = 64.0;
public static const float2 SkyViewSize = float2(192.0, 108.0);

// The Earth's air at the ground, and how fast it gets thinner; its ozone lies in a layer around 25 km
static const float3 RayleighAtGround = float3(0.005802, 0.013558, 0.033100);
public static const float RayleighHeight = 8.0;
static const float MieAtGround = 0.003996;
static const float MieLossAtGround = 0.004440;
static const float MieHeight = 1.2;
static const float3 OzoneLoss = float3(0.000650, 0.001881, 0.000085);
static const float OzoneMiddle = 25.0;
static const float OzoneHalfWidth = 15.0;

// The share of the haze's light that goes evenly to all sides; the rest goes mostly on ahead
static const float SidewaysShare = 0.3;

// How bright a sun is above the Earth's air that gives Light on the ground on a clear day, straight overhead
public float3 AboveAir(float3 Light)
{
    const float3 Lost = RayleighAtGround * RayleighHeight + MieLossAtGround * MieHeight + OzoneLoss * OzoneHalfWidth;
    return Light * exp(Lost);
}

// What the air does at Height
public FMedium SampleAir(FAir Air, float Height)
{
    FMedium Medium;
    const float Above = max(Height, 0.0);
    Medium.Rayleigh = RayleighAtGround * (Air.Density * exp(-Above / RayleighHeight));
    const float Haze = Air.Haze * exp(-Above / MieHeight);
    Medium.Mie = MieAtGround * Haze;
    const float Ozone = Air.Density * max(1.0 - abs(Above - OzoneMiddle) / OzoneHalfWidth, 0.0);
    Medium.Extinction = max(Medium.Rayleigh + MieLossAtGround * Haze + OzoneLoss * Ozone, 1e-9);
    return Medium;
}

// How much of a way of Length lies in a layer of air or fog, as the length of the same way through its thickest part. The
// layer is evenly thick below its start and thins to about a third over each Fall above it. The way starts Above the
// layer's start and rises by Rise per length
public float CrossLayer(float Above, float Rise, float Length, float Fall)
{
    const float End = Above + Rise * Length;
    if (abs(End - Above) < 1e-3 * Fall)
    {
        return Length * exp(-max(0.5 * (Above + End), 0.0) / Fall);
    }
    const float Below = min(End, 0.0) - min(Above, 0.0);
    const float Thinning = Fall * (exp(-max(Above, 0.0) / Fall) - exp(-max(End, 0.0) / Fall));
    return (Below + Thinning) / Rise;
}

// How long a way through such a layer is until Passed lies behind it, counted as CrossLayer does; the way must go that far.
// 0 for nothing passed, as from far above, where the layer is too thin for numbers
public float ReachInLayer(float Above, float Rise, float Passed, float Fall)
{
    if (Passed <= 0.0 || Above > 40.0 * Fall && Rise > -1e-5)
    {
        return 0.0;
    }
    if (abs(Rise) < 1e-5)
    {
        return Passed * exp(max(Above, 0.0) / Fall);
    }

    // First the evenly thick part, for a way that starts in it
    const float Even = max(-Above, 0.0) / max(Rise, 1e-5);
    if (Above <= 0.0 && (Rise < 0.0 || Passed <= Even))
    {
        return Passed;
    }
    const float Start = Above <= 0.0 ? Even : 0.0;
    const float From = max(Above, 0.0);
    const float Thickness = exp(-From / Fall) - (Passed - Start) * Rise / Fall;
    if (Thickness > 1.0)
    {
        // Down through the thinner part and into the thickest
        return -From / Rise + Passed - Fall * (exp(-From / Fall) - 1.0) / Rise;
    }
    return Start + (-Fall * log(max(Thickness, 1e-20)) - From) / Rise;
}

// The share of light that gets through the air from Height along Cosine over Distance, over a flat ground
public float3 ThroughAir(FAir Air, float Height, float Cosine, float Distance)
{
    const float Clean = Air.Density * CrossLayer(Height, Cosine, Distance, RayleighHeight);
    const float Dusty = Air.Haze * CrossLayer(Height, Cosine, Distance, MieHeight);
    return exp(-(RayleighAtGround * Clean + MieLossAtGround * Dusty));
}

// The share of scattered light that the air, then its haze, sends on at an angle of cosine Cosine from its way
public float2 Phases(float Cosine)
{
    const float G = 0.8;
    const float Rayleigh = 3.0 / (16.0 * Pi) * (1.0 + Cosine * Cosine);
    const float Mie = 3.0 / (8.0 * Pi) * (1.0 - G * G) * (1.0 + Cosine * Cosine)
                      / ((2.0 + G * G) * pow(1.0 + G * G - 2.0 * G * Cosine, 1.5));
    return float2(Rayleigh, lerp(Mie, 1.0 / (4.0 * Pi), SidewaysShare));
}

// The squared distance from the planet's middle, less its radius squared: exact near the ground, where the
// distance itself is not
float SquareAbove(float Radius, float Height)
{
    return Height * (2.0 * Radius + Height);
}

// How high a line of sight from Height along Cosine is after Distance
public float HeightAlong(float Radius, float Height, float Cosine, float Distance)
{
    const float Square = SquareAbove(Radius, Height) + Distance * (Distance + 2.0 * (Radius + Height) * Cosine);
    return Square / (sqrt(max(Radius * Radius + Square, 0.0)) + Radius);
}

// The cosine of the planet's edge, seen from Height
public float HorizonCosine(float Radius, float Height)
{
    return -sqrt(SquareAbove(Radius, Height)) / (Radius + Height);
}

// The cosine just above the planet's edge, seen from Height, where the sky has no ground mixed in
public float LowestSky(float Radius, float Height)
{
    return HorizonCosine(Radius, Height) + 1e-4;
}

// How far it is from Height along Cosine, which points below the planet's edge, to the ground
float DistanceToGround(float Radius, float Height, float Cosine)
{
    const float Toward = -(Radius + Height) * Cosine;
    return Toward - sqrt(max(Toward * Toward - SquareAbove(Radius, Height), 0.0));
}

// The distances from Height along Cosine at which a line goes into the air and leaves it; false when it misses the air
bool CrossAir(float Radius, float Height, float Cosine, out float Enter, out float Leave)
{
    const float Toward = -(Radius + Height) * Cosine;
    const float Square = Toward * Toward + (AirHeight - Height) * (2.0 * Radius + AirHeight + Height);
    const float Half = sqrt(max(Square, 0.0));
    Enter = Height > AirHeight ? Toward - Half : 0.0;
    Leave = Toward + Half;
    return Square >= 0.0 && Leave > 0.0;
}

// The part of a line of sight that goes through air: how far away it starts, how long it is, and whether it ends on
// the ground, as bGround says. False when there is none
public bool FindPath(FAir Air, float Height, float Cosine, bool bGround, out float Start, out float Length)
{
    float Leave;
    const bool bAir = CrossAir(Air.PlanetRadius, Height, Cosine, Start, Leave);
    const float End = bGround ? DistanceToGround(Air.PlanetRadius, Height, Cosine) : Leave;
    Length = max(End - Start, 0.0);
    return bAir || bGround;
}

// The place of Value, 0 to 1, between the middles of the first and the last of Count texels
public float ToTexels(float Value, float Count)
{
    return (0.5 + saturate(Value) * (Count - 1.0)) / Count;
}

// The value, 0 to 1, of the texel whose middle is at Pixel, of Count
public float FromTexels(float Pixel, float Count)
{
    return (Pixel - 0.5) / (Count - 1.0);
}

// The height and the cosine whose way out of the air the transmittance table keeps at Value, each 0 to 1
public void FromTransmittance(float Radius, float2 Value, out float Height, out float Cosine)
{
    const float Whole = sqrt(SquareAbove(Radius, AirHeight));
    const float Edge = Whole * Value.y;
    Height = Edge * Edge / (sqrt(Radius * Radius + Edge * Edge) + Radius);
    const float Shortest = AirHeight - Height;
    const float Way = Shortest + Value.x * (Edge + Whole - Shortest);
    Cosine = Way <= 0.0 ? 1.0 : (Whole * Whole - Edge * Edge - Way * Way) / (2.0 * (Radius + Height) * Way);
    Cosine = clamp(Cosine, -1.0, 1.0);
}

// The share of light that comes from space to Height, in the air, from along Cosine, which does not meet the ground
float3 ReadTransmittance(uint Table, float Radius, float Height, float Cosine)
{
    const float Whole = sqrt(SquareAbove(Radius, AirHeight));
    const float Edge = sqrt(SquareAbove(Radius, Height));
    float Enter;
    float Leave;
    CrossAir(Radius, Height, Cosine, Enter, Leave);
    const float Shortest = AirHeight - Height;
    const float2 Value = float2((Leave - Shortest) / max(Edge + Whole - Shortest, 1e-6), Edge / Whole);
    const float2 Place = float2(ToTexels(Value.x, TransmittanceSize.x), ToTexels(Value.y, TransmittanceSize.y));
    return Textures[NonUniformResourceIndex(Table)].SampleLevel(Place, 0.0).rgb;
}

// The share of light that comes from space to any Height from along Cosine, which does not meet the ground
public float3 FromSpace(uint Table, float Radius, float Height, float Cosine)
{
    const float Seen = max(Cosine, HorizonCosine(Radius, Height));
    if (Height <= AirHeight)
    {
        return ReadTransmittance(Table, Radius, Height, Seen);
    }
    float Enter;
    float Leave;
    if (!CrossAir(Radius, Height, Seen, Enter, Leave))
    {
        return float3(1.0);
    }
    const float AtEntry = ((Radius + Height) * Seen + Enter) / (Radius + AirHeight);
    return ReadTransmittance(Table, Radius, AirHeight, AtEntry);
}

// The share of the sun's light that reaches Height when the sun stands at Cosine; it fades out as the sun's disk goes
// behind the planet's edge
public float3 SunFromSpace(uint Table, float Radius, float Height, float Cosine)
{
    const float Above = (Cosine - HorizonCosine(Radius, Height)) * (Radius + Height) / Radius;
    const float Shown = smoothstep(-SunRadius, SunRadius, Above);
    return Shown > 0.0 ? FromSpace(Table, Radius, Height, Cosine) * Shown : float3(0.0);
}

// The magnitude of the dimmest star seen through a sky that is this bright, in nits: none by day, the brightest in dusk, and
// over six in a dark night
public float StarLimit(float Brightness)
{
    return -1.0 - 0.75 * log2(max(Brightness, 1e-7));
}

// The same for a picture with Exposure, where a sky that comes out black hides nothing: the rim of the air by day, seen from
// space
public float StarLimit(float Brightness, float Exposure)
{
    const float Shown = Brightness * Exposure;
    return StarLimit(min(Brightness, 8000.0 * Shown * Shown * Shown));
}

// The light scattered more than once that reaches a point at Height when the sun stands at Cosine
public float3 ReadScattering(uint Table, float Height, float Cosine)
{
    const float2 Place = float2(ToTexels(Cosine * 0.5 + 0.5, ScatteringSize.x), ToTexels(Height / AirHeight, ScatteringSize.y));
    return Textures[NonUniformResourceIndex(Table)].SampleLevel(Place, 0.0).rgb;
}

// The light the ground gets from the sky, over pi, when the sun stands at Cosine there; finest while the sun is low
public float3 ReadGroundLight(uint Table, float Cosine)
{
    const float Value = 0.5 + 0.5 * sign(Cosine) * sqrt(abs(Cosine));
    return Textures[NonUniformResourceIndex(Table)].SampleLevel(float2(ToTexels(Value, GroundLightSize), 0.5), 0.0).rgb;
}

// The angles from straight up that the sky view keeps from Height: the planet's edge, and the end of its upper half.
// That end is straight up, and moves to the edge of the air as the eye leaves it, so a thin rim keeps its detail
void GetViewAngles(float Radius, float Height, out float Horizon, out float Top)
{
    Horizon = acos(HorizonCosine(Radius, Height));
    const float Rim = Height > AirHeight ? Pi - asin((Radius + AirHeight) / (Radius + Height)) : Pi * 0.5;
    Top = smoothstep(0.7 * AirHeight, AirHeight, Height) * Rim;
}

// The direction the sky view keeps at the texel whose middle is at Pixel, from Height, with Z up and the sun over X;
// bGround is true for the half below the planet's edge
public float3 FromSkyView(float Radius, float Height, float2 Pixel, out bool bGround)
{
    float Horizon;
    float Top;
    GetViewAngles(Radius, Height, Horizon, Top);
    const float Half = SkyViewSize.y * 0.5;
    bGround = Pixel.y < Half;
    const float Away = FromTexels(bGround ? Half - Pixel.y : Pixel.y - Half, Half);
    const float Angle = Horizon + Away * Away * (bGround ? Pi - Horizon : Top - Horizon);
    const float Side = FromTexels(Pixel.x, SkyViewSize.x);
    const float Turn = 2.0 * asin(Side);
    return float3(sin(Angle) * cos(Turn), sin(Angle) * sin(Turn), cos(Angle));
}

// What the sky view keeps from Height at Cosine from straight up, where Turn is the cosine of how far around from the
// sun: light of a sun of TableSun, and how much it counts for the exposure
float4 ReadSkyAt(uint Table, float Radius, float Height, float Cosine, float Turn)
{
    float Horizon;
    float Top;
    GetViewAngles(Radius, Height, Horizon, Top);
    const float Angle = acos(clamp(Cosine, -1.0, 1.0));
    const bool bGround = Angle > Horizon;
    const float Away = sqrt(saturate((Angle - Horizon) / (bGround ? Pi - Horizon : Top - Horizon)));
    const float Half = ToTexels(Away, SkyViewSize.y * 0.5) * 0.5;
    const float Side = sqrt(0.5 - 0.5 * clamp(Turn, -1.0, 1.0));
    const float2 Place = float2(ToTexels(Side, SkyViewSize.x), bGround ? 0.5 - Half : 0.5 + Half);
    return Textures[NonUniformResourceIndex(Table)].SampleLevel(Place, 0.0);
}

// What the sky view keeps in Direction from Height, with the sun in the direction Sun
public float4 ReadSkyView(uint Table, float Radius, float Height, float3 Direction, float3 Sun)
{
    // Straight up and down, and under a sun straight up, any way around will do
    const float Lengths = length(Direction.xy) * length(Sun.xy);
    const float Turn = Lengths > 1e-6 ? dot(Direction.xy, Sun.xy) / Lengths : 1.0;
    return ReadSkyAt(Table, Radius, Height, Direction.z, Turn);
}

// The same for the sky alone: below the planet's edge, the sky just above it at the same angle from the sun
public float4 ReadSkyAbove(uint Table, float Radius, float Height, float3 Direction, float3 Sun)
{
    const float Lowest = LowestSky(Radius, Height);
    if (Direction.z >= Lowest)
    {
        return ReadSkyView(Table, Radius, Height, Direction, Sun);
    }
    const float Lengths = sqrt(1.0 - Lowest * Lowest) * length(Sun.xy);
    const float Turn = Lengths > 1e-6 ? (dot(Direction, Sun) - Lowest * Sun.z) / Lengths : 1.0;
    return ReadSkyAt(Table, Radius, Height, Lowest, Turn);
}
