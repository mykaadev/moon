// The clouds of a view, followed along the way through each second pixel of every second row, then smoothed: how much of the
// sun's light and of the light from all around they send to the eye, how much of the picture behind them stays, and how far away
// they are. And the shadow they throw: how much light comes through the layer, seen along the light of the meshes

import Atmosphere;
import Clouds;
import Common;
import HalfSize;
import Lighting;

struct FCloudMarchConstants
{
    // The scene's constants, with the clouds
    FSceneConstants* Scene;

    // How high the eye is above the ground, and the planet's radius, in kilometers
    float Height;
    float PlanetRadius;

    // Where the middle of the picture looks, and the scene's depth image
    float3 Forward;
    uint Depth;

    // The way from the picture's middle to its right edge, and to its top edge, a centimeter in front of the eye, with the
    // nearest distance seen, in centimeters, and the marched image, for smoothing it
    float3 Right;
    float NearClip;
    float3 Up;
    uint Marched;

    // How long the steps are, as times the best
    float StepLength;
};

[[vk::push_constant]]
ConstantBuffer<FCloudMarchConstants> Constants;

static const float Kilometer = 1e5;

// The most steps of a way, how much farther one goes in clear air, and after how many clear ones in a row
static const int MostSteps = 192;
static const float ClearStep = 3.0;
static const int ClearInARow = 4;

// How many times the way between a clear point and a cloud is halved to find its edge
static const int EdgeSteps = 4;

// The length of a step as a share of its distance: about what a few pixels cover
static const float StepPerDistance = 0.005;

// The longest way through the clouds, in kilometers, and the share of light where it ends
static const float Farthest = 60.0;
static const float LeastLight = 0.02;

// How far toward the sun the light is followed, in kilometers: four steps between these
static const float SunSteps[5] = { 0.0, 0.07, 0.22, 0.6, 1.5 };

// How many heights of the layer its shadow adds up
static const int ShadowSteps = 12;

[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// The two distances at which a line from the eye along Cosine is as high as Height; the first is past the second when it never is
float2 CrossHeight(float Cosine, float Height)
{
    const float Toward = -(Constants.PlanetRadius + Constants.Height) * Cosine;
    const float Square = Toward * Toward - (Constants.Height - Height) * (2.0 * Constants.PlanetRadius + Constants.Height + Height);
    const float Half = sqrt(max(Square, 0.0));
    return Square < 0.0 ? float2(1.0, -1.0) : float2(Toward - Half, Toward + Half);
}

// Where the first part of the way along Cosine that lies in the clouds' layer, and in front of End, starts and ends
float2 FindLayer(FClouds Clouds, float Cosine, float End)
{
    const float2 Low = CrossHeight(Cosine, Clouds.Bottom);
    const float2 High = CrossHeight(Cosine, Clouds.Bottom + Clouds.Thickness);
    if (High.x > High.y || High.y <= 0.0)
    {
        return float2(0.0);
    }
    float2 Part = float2(Low.y, High.y);
    if (Constants.Height >= Clouds.Bottom)
    {
        Part = float2(max(High.x, 0.0), Low.x <= Low.y && Low.x > 0.0 ? Low.x : High.y);
    }

    // It ends on the planet's ground, whether or not that is drawn
    const float2 Ground = CrossHeight(Cosine, 0.0);
    const float Stop = Ground.x <= Ground.y && Ground.y > 0.0 && Cosine < 0.0 ? min(End, max(Ground.x, 0.0)) : End;
    return float2(Part.x, min(min(Part.y, Part.x + Farthest), Stop));
}

// The share of light that a cloud sends on at an angle of cosine Cosine from its way, mostly ahead and a little back; with
// less than 1 of Share more evenly
float GetCloudPhase(float Cosine, float Share)
{
    const float Ahead = 0.75 * Share;
    const float Back = -0.25 * Share;
    const float First = (1.0 - Ahead * Ahead) / pow(1.0 + Ahead * Ahead - 2.0 * Ahead * Cosine, 1.5);
    const float Second = (1.0 - Back * Back) / pow(1.0 + Back * Back - 2.0 * Back * Cosine, 1.5);
    return lerp(First, Second, 0.35) / (4.0 * Pi);
}

// How much cloud lies between a point and the sun: the point is at Place and at the share Up of the layer's height, Distance
// from the eye
float GetCloudToSun(FClouds Clouds, float2 Place, float Up, float Distance)
{
    // Straight up leans as the planet curves
    const float Rise = dot(Clouds.Sun, normalize(float3(Place, Constants.PlanetRadius))) / Clouds.Thickness;
    float Depth = 0.0;
    for (int Index = 0; Index < 4; ++Index)
    {
        const float Along = 0.5 * (SunSteps[Index] + SunSteps[Index + 1]) * Clouds.Size;
        const float Length = (SunSteps[Index + 1] - SunSteps[Index]) * Clouds.Size;
        Depth += GetCloud(Clouds, Place + Clouds.Sun.xy * Along, Up + Rise * Along, Distance, false) * Length;
    }
    return Depth * CloudLoss;
}

// The share of the layer's height that a line from the eye along Cosine is at after Distance
float GetShareUp(FClouds Clouds, float Cosine, float Distance)
{
    return (HeightAlong(Constants.PlanetRadius, Constants.Height, Cosine, Distance) - Clouds.Bottom) / Clouds.Thickness;
}

// Where a cloud starts, between a clear point and one inside it
float FindEdge(FClouds Clouds, float3 Direction, float Clear, float Inside)
{
    for (int Index = 0; Index < EdgeSteps; ++Index)
    {
        const float Middle = 0.5 * (Clear + Inside);
        const bool bInside = GetCloud(Clouds, Direction.xy * Middle, GetShareUp(Clouds, Direction.z, Middle), Middle, true) > 0.0;
        Clear = bInside ? Clear : Middle;
        Inside = bInside ? Middle : Inside;
    }
    return Inside;
}

// The shares of the light of the sun and of the light from all around that the clouds send to the eye, the share of the
// picture that stays, and the distance of the clouds, in kilometers, times the share that does not
[shader("fragment")]
float4 MarchMain(FScreenOutput Input) : SV_Target
{
    const FClouds Clouds = Constants.Scene.Clouds;
    uint2 Size;
    DepthMaps[NonUniformResourceIndex(Constants.Depth)].GetDimensions(Size.x, Size.y);
    const uint2 Small = uint2(Input.Position.xy);
    const uint2 Pixel = GetWhole(Small, Size);
    const float Depth = DepthMaps[NonUniformResourceIndex(Constants.Depth)].Load(int3(int2(Pixel), 0));
    const float2 Corner = ((float2(Pixel) + 0.5) / float2(Size) * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Ray = Constants.Forward + Constants.Right * Corner.x + Constants.Up * Corner.y;
    const float3 Direction = normalize(Ray);
    const float Surface = Depth > 0.0 ? Constants.NearClip / Depth * length(Ray) / Kilometer : 1e9;
    const float2 Part = FindLayer(Clouds, Direction.z, Surface);
    if (Part.y <= Part.x)
    {
        return float4(0.0, 0.0, 1.0, 0.0);
    }
    const float Cosine = dot(Direction, Clouds.Sun);
    const float3 Phases = float3(GetCloudPhase(Cosine, 1.0), GetCloudPhase(Cosine, 0.5), GetCloudPhase(Cosine, 0.25));
    const float Shortest = 0.016 * Clouds.Size * Constants.StepLength;
    const float PerDistance = StepPerDistance * Constants.StepLength;
    const float Longest = max((Part.y - Part.x) / 24.0, 0.01);

    float Through = 1.0;
    float2 Sent = float2(0.0);
    float Away = 0.0;
    int Clear = ClearInARow;
    float LastClear = 0.0;
    float Distance = Part.x + min(max(Shortest, Part.x * PerDistance), Longest) * GetStart(Small);
    for (int Index = 0; Index < MostSteps && Distance < Part.y && Through > LeastLight; ++Index)
    {
        // Steps as long as what one can see there, longer where little light is left to lose, and in clear air
        const float Step = min(max(Shortest, Distance * PerDistance), Longest) * lerp(3.0, 0.8, Through);
        const float Up = GetShareUp(Clouds, Direction.z, Distance);
        const float2 Place = Direction.xy * Distance;
        const float Cloud = GetCloud(Clouds, Place, Up, Distance, true);
        if (Cloud <= 0.0)
        {
            ++Clear;
            LastClear = Distance;
            Distance += Clear > ClearInARow ? Step * ClearStep : Step;
            continue;
        }
        if (LastClear > 0.0)
        {
            // Into a cloud: back to its edge, or pixels side by side would start at other depths of it and show as dots
            Distance = FindEdge(Clouds, Direction, LastClear, Distance);
            LastClear = 0.0;
            Clear = 0;
            continue;
        }

        // The light scattered once, and two wider copies of it that get deeper, for light scattered many times. With these shares
        // a thick cloud sends back four fifths of the light, as a real one does
        const float ToSun = GetCloudToSun(Clouds, Place, Up, Distance);
        const float3 Arrives = exp(-ToSun * float3(1.0, 0.35, 0.08)) * float3(1.0, 1.0, 2.2);
        const float Kept = exp(-Cloud * CloudLoss * Step);
        const float Gives = Through * (1.0 - Kept);
        Sent += Gives * float2(dot(Arrives, Phases), lerp(0.4, 1.0, saturate(Up * 1.4)));
        Away += Gives * Distance;
        Through *= Kept;
        Distance += Step;
    }

    // The little light left where a way ends early counts as taken
    const float Stays = saturate((Through - LeastLight) / (1.0 - LeastLight));
    const float More = (1.0 - Stays) / max(1.0 - Through, 1e-4);
    return float4(Sent * More, Stays, min(Away * More, 60000.0));
}

// How near the surface behind the small pixel Small is
float GetNearnessBehind(int2 Small, uint2 Whole)
{
    const int2 Place = int2(GetWhole(uint2(max(Small, int2(0))), Whole));
    const float Depth = DepthMaps[NonUniformResourceIndex(Constants.Depth)].Load(int3(Place, 0));
    return GetNearness(Depth, Constants.NearClip, Farthest * Kilometer);
}

// The mean of two by two pixels of the marched image, whose starts lie a quarter of a step apart, of those only in front of the
// same surface. More would hide the starts better, and the clouds' edges too
[shader("fragment")]
float4 SmoothMain(FScreenOutput Input) : SV_Target
{
    const Sampler2D Marched = Textures[NonUniformResourceIndex(Constants.Marched)];
    uint2 Size;
    Marched.GetDimensions(Size.x, Size.y);
    uint2 Whole;
    DepthMaps[NonUniformResourceIndex(Constants.Depth)].GetDimensions(Whole.x, Whole.y);
    const int2 Pixel = int2(Input.Position.xy);
    const float4 Seen = float4(GetNearnessBehind(Pixel, Whole), GetNearnessBehind(Pixel + int2(1, 0), Whole),
                               GetNearnessBehind(Pixel + int2(0, 1), Whole), GetNearnessBehind(Pixel + int2(1, 1), Whole));
    const float Here = Seen[0];
    const float2 Slope = float2(GetSlope(GetNearnessBehind(Pixel - int2(1, 0), Whole), Here, Seen[1]),
                                GetSlope(GetNearnessBehind(Pixel - int2(0, 1), Whole), Here, Seen[2]));
    float4 Sum = float4(0.0);
    float Count = 0.0;
    for (int Index = 0; Index < 4; ++Index)
    {
        const int2 Away = int2(Index & 1, Index >> 1);
        const float Weight = GetSameSurface(Seen[Index], Here, Slope, float2(Away));
        Sum += Marched.Load(int3(min(Pixel + Away, int2(Size) - 1), 0)) * Weight;
        Count += Weight;
    }
    return Sum / max(Count, 1.0);
}

// The share of the light of the meshes that comes through the whole layer, along the way that starts at its bottom here
[shader("fragment")]
float ShadowMain(FScreenOutput Input) : SV_Target
{
    const FClouds Clouds = Constants.Scene.Clouds;
    const float2 Place = Clouds.ShadowMiddle - Clouds.Place + (Input.TextureCoordinate - 0.5) * ShadowWidth;
    float Depth = 0.0;
    for (int Index = 0; Index < ShadowSteps; ++Index)
    {
        const float Up = (float(Index) + 0.5) / float(ShadowSteps);
        Depth += GetCloud(Clouds, Place + Clouds.Lean * (Up * Clouds.Thickness), Up, 0.0, false);
    }
    const float Step = length(float3(Clouds.Lean, 1.0)) * Clouds.Thickness / float(ShadowSteps);
    return ThroughLayer(Depth * Step * CloudLoss);
}
