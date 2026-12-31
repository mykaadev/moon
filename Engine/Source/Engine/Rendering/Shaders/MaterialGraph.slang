// What the shaders that material graphs write are made of. Such a shader has one function, which turns a point of a
// surface into what its material says there; the pixels, the light and the views are the same for all of them
module MaterialGraph;

import Common;
import GraphPixels;
import Instance;
import Lighting;
import MeshSurface;
import ShownSurface;

// True in the pipelines for the views that show something else than the lit scene
[[vk::constant_id(2)]]
const bool bShowsView = false;

// The point of a surface that a graph looks at
public struct FGraphPoint
{
    // Its place on the mesh's texture, and how far that is one pixel to the right and one down
    public float2 Texture;
    public float2 TextureAcrossX;
    public float2 TextureAcrossY;

    // Its place in the world in centimeters as if no wind blew, and how far that is one pixel to the right and one down
    public float3 World;
    public float3 WorldAcrossX;
    public float3 WorldAcrossY;

    // The way that the surface faces, and the way to the eye
    public float3 Normal;
    public float3 ToEye;

    // How far away the eye is, in centimeters
    public float Distance;

    // The seconds that the world has run
    public float Time;

    // The values of the scene, which ReadSceneValue reads
    public FSceneValue* Values;
};

// What a graph says of a point
public struct FGraphSurface
{
    // The color, linear
    public float3 Color;
    public float Metallic;
    public float Roughness;
    public float Occlusion;

    // How the normal leans: to the right and up of the texture, and away from the surface
    public float3 Normal;

    // The light that it gives off, in nits
    public float3 Glow;
};

// A pixel that a graph's shader works out
public struct FGraphPixel
{
    // What the graph looks at, and the numbers and images of its material
    public FGraphPoint Point;
    public float4* Numbers;

    // Where it is on the picture, and what it shows
    public uint2 Place;
    public FShownPixel Shown;
};

// What a graph looks at in the point Input
public FGraphPoint GetGraphPoint(FSurfacePoint Input, FSurfaceChange Change, bool bFrontFace)
{
    FGraphPoint At;
    At.Texture = Input.TextureCoordinate;
    At.TextureAcrossX = Change.CoordinateAcrossX;
    At.TextureAcrossY = Change.CoordinateAcrossY;
    At.World = Draw.Eye + Input.RestPosition;
    At.WorldAcrossX = Change.PositionAcrossX;
    At.WorldAcrossY = Change.PositionAcrossY;
    At.Normal = normalize(bFrontFace ? Input.Normal : -Input.Normal);
    const float3 ToEye = Draw.Scene.Eye - Input.WorldPosition;
    At.Distance = length(ToEye);
    At.ToEye = ToEye / max(At.Distance, 1e-4);
    At.Time = Draw.Scene.Time;
    At.Values = Draw.Scene.Values;
    return At;
}

// The numbers and images that lie behind the material of Section
public float4* GetNumbers(FMaterial* Materials, FSection Section)
{
    return (float4*)(Materials + Section.Material + 1);
}

// Finds the pixel that Thread lights among those of the shader that runs; false past the last one
public bool FindGraphPixel(uint2 Thread, out FGraphPixel Pixel)
{
    Pixel = {};
    const uint Index = Thread.y * GraphRowGroups * GraphGroupSize + Thread.x;
    FGraphPixels* Graphs = Draw.Graphs;
    const uint Place = Graphs.Firsts[Draw.Graph] + Index;
    if (Place >= Graphs.Ends[Draw.Graph])
    {
        return false;
    }
    Pixel.Place = UnpackPlace(GetPlaces(Graphs)[Place]);
    const float2 Middle = float2(Pixel.Place) + 0.5;
    Pixel.Shown = FindSurface(Middle, GetPacked(Middle));
    Pixel.Numbers = GetNumbers(Draw.Materials, Draw.Sections[Pixel.Shown.Point.Section]);
    Pixel.Point = GetGraphPoint(Pixel.Shown.Point, Pixel.Shown.Change, Pixel.Shown.bFrontFace);
    return true;
}

// The surface in the point Input, of which its graph says Look
public FSurface MakeGraphSurface(FGraphSurface Look, FSurfacePoint Input, FSurfaceChange Change, bool bFrontFace)
{
    const FSection Section = Draw.Sections[Input.Section];
    const FPrimitive Instance = Draw.Primitives[Section.Primitive];
    const float3 VertexNormal = normalize(Input.Normal);
    const bool bMirrored = (Instance.Flags & InstanceMirrored) != 0;
    float3 Normal = VertexNormal;
    if (any(Look.Normal.xy != 0.0))
    {
        Normal = BentNormal(Input, bMirrored, Change.CoordinateAcrossX, Change.CoordinateAcrossY, VertexNormal,
                            Change.PositionAcrossX, Change.PositionAcrossY, Look.Normal);
    }
    FSurface Surface;
    Surface.Position = Input.WorldPosition;
    Surface.BaseColor = saturate(Look.Color) * Instance.Tint;
    Surface.Metallic = saturate(Look.Metallic);
    Surface.Roughness = saturate(Look.Roughness);
    Surface.Occlusion = saturate(Look.Occlusion);
    Surface.Emissive = max(Look.Glow, 0.0) * Instance.EmissiveScale;
    SetNormals(Surface, Draw.Materials[Section.Material], Normal, VertexNormal, bFrontFace);
    Surface.Stray = Input.Stray;
    return Surface;
}

// Keeps the light of Pixel, whose graph says Look of it
public void LightGraphPixel(FGraphPixel Pixel, FGraphSurface Look)
{
    const FSurfacePoint Input = Pixel.Shown.Point;
    const FSurfaceChange Change = Pixel.Shown.Change;
    const FSurface Surface = MakeGraphSurface(Look, Input, Change, Pixel.Shown.bFrontFace);
    const float4 Light = bShowsView ? ShowSurface(Input, Change, Pixel.Shown.Source, Surface) : Lit(Surface);
    WritePixelLight(GetPixelLight(Draw.Graphs, Pixel.Place, Draw.Scene.PictureSize), Light.rgb, GetOwnVelocity(Input));
}

// The point one pixel to the right of At, and the one a pixel below. What a graph makes of these says how fast it changes, which
// picks the size of an image that is calm
public FGraphPoint StepRight(FGraphPoint At)
{
    At.Texture += At.TextureAcrossX;
    At.World += At.WorldAcrossX;
    return At;
}

public FGraphPoint StepDown(FGraphPoint At)
{
    At.Texture += At.TextureAcrossY;
    At.World += At.WorldAcrossY;
    return At;
}

// The value at Place among those of the scene; Else when the scene does not have it
public float3 ReadSceneValue(FGraphPoint At, float Place, float3 Else)
{
    const FSceneValue Value = At.Values[uint(Place)];
    return Value.bGiven != 0 ? Value.Value : Else;
}

// The image Number at Place, which changes by AcrossX and AcrossY from one pixel to the next
public float4 ReadImage(float Number, float2 Place, float2 AcrossX, float2 AcrossY)
{
    return SampleImage(uint(Number), Place, AcrossX, AcrossY);
}

// How a normal image leans the surface, Strength times as much as painted
public float3 ReadTilt(float Number, float2 Place, float2 AcrossX, float2 AcrossY, float Strength)
{
    // Texture 0 is white, which leans; a material without the image stays flat
    if (Number == 0.0)
    {
        return float3(0.0, 0.0, 1.0);
    }
    const float2 Tilt = ReadImage(Number, Place, AcrossX, AcrossY).rg * 2.0 - 1.0;
    return float3(Tilt * Strength, sqrt(saturate(1.0 - dot(Tilt, Tilt))));
}

// A number from 0 to 1 for each corner of a grid
float GetCorner(int3 Corner)
{
    uint3 Mixed = uint3(Corner) * uint3(1664525u, 1013904223u, 2654435761u);
    uint Hash = Mixed.x ^ Mixed.y ^ Mixed.z;
    Hash = (Hash ^ (Hash >> 16)) * 73244475u;
    Hash = (Hash ^ (Hash >> 16)) * 73244475u;
    return float(Hash >> 8) * (1.0 / 16777215.0);
}

// Soft spots from 0 to 1, one unit of Place large, with Detail layers, each half as large as the one before it
public float GetNoise(float3 Place, float Detail)
{
    const uint Layers = uint(clamp(Detail, 1.0, 8.0));
    float Sum = 0.0;
    float Most = 0.0;
    float Share = 1.0;
    for (uint Layer = 0; Layer < Layers; ++Layer)
    {
        const float3 Corner = floor(Place);
        const float3 Inside = Place - Corner;
        const float3 Way = Inside * Inside * (3.0 - 2.0 * Inside);
        const int3 At = int3(Corner);
        const float4 Lower = float4(GetCorner(At), GetCorner(At + int3(1, 0, 0)), GetCorner(At + int3(0, 1, 0)),
                                    GetCorner(At + int3(1, 1, 0)));
        const float4 Upper = float4(GetCorner(At + int3(0, 0, 1)), GetCorner(At + int3(1, 0, 1)),
                                    GetCorner(At + int3(0, 1, 1)), GetCorner(At + int3(1, 1, 1)));
        const float4 Across = lerp(Lower, Upper, Way.z);
        const float2 Along = lerp(Across.xz, Across.yw, Way.x);
        Sum += lerp(Along.x, Along.y, Way.y) * Share;
        Most += Share;
        Share *= 0.5;
        Place = Place * 2.0 + 17.0;
    }
    return Sum / Most;
}

// 0 where the surface faces the eye and 1 at its edges; a higher Power keeps closer to the edges
public float GetEdge(FGraphPoint At, float Power)
{
    return pow(saturate(1.0 - dot(At.Normal, At.ToEye)), max(Power, 0.001));
}

// First over Second, and 0 where that is 0
public vector<float, N> Divide<let N : int>(vector<float, N> First, vector<float, N> Second)
{
    return select(Second != 0.0, First / select(Second != 0.0, Second, 1.0), 0.0);
}

public float Divide(float First, float Second)
{
    return Second != 0.0 ? First / Second : 0.0;
}

// The part of the way from ToLow to ToHigh that Value is on from FromLow to FromHigh
public vector<float, N> Remap<let N : int>(vector<float, N> Value, float FromLow, float FromHigh, float ToLow, float ToHigh)
{
    return ToLow + (Value - FromLow) * Divide(ToHigh - ToLow, FromHigh - FromLow);
}

public float Remap(float Value, float FromLow, float FromHigh, float ToLow, float ToHigh)
{
    return ToLow + (Value - FromLow) * Divide(ToHigh - ToLow, FromHigh - FromLow);
}

// 0 up to From, 1 after To, and soft between them. It turns around when To is less
public vector<float, N> StepBetween<let N : int>(vector<float, N> Value, float From, float To)
{
    const vector<float, N> Way = saturate(Remap(Value, From, To, 0.0, 1.0));
    return Way * Way * (3.0 - 2.0 * Way);
}

public float StepBetween(float Value, float From, float To)
{
    const float Way = saturate(Remap(Value, From, To, 0.0, 1.0));
    return Way * Way * (3.0 - 2.0 * Way);
}
