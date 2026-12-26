// The visibility buffer: meshes write which triangle each pixel shows, and one pass over the picture then works out
// the surface and the light of each pixel once, however many triangles were drawn over it

import Common;
import Instance;
import Lighting;
import MeshSurface;
import Wind;

// Set in the second number of a pixel that occlusion culling's second pass drew
static const uint SecondPassBit = 1u << 31;

struct FVisibleVertex
{
    float4 Position : SV_Position;

    // Its place in the list of visible sections
    nointerpolation uint Slot : SLOT;
};

[shader("vertex")]
FVisibleVertex VertexMain([[vk::location(0)]] float3 Position : POSITION, uint Slot : SV_VulkanInstanceID)
{
    FVisibleVertex Output;
    const FSection Section = Draw.Sections[Draw.Visible[Slot]];
    const FPrimitive Primitive = Draw.Primitives[Section.Primitive];
    const float3 Place = SwayPlace(Draw.Scene.Wind, Primitive, Section.Material, Draw.Eye,
                                   PlacePoint(Primitive, Draw.Eye, Position));
    Output.Position = Transform(Draw.Scene.ViewProjection, float4(Place, 1.0));
    Output.Slot = Slot;
    return Output;
}

// What a pixel shows: its slot counted from 1, as 0 is no mesh, and its triangle's number in the draw
uint2 PackPixel(uint Slot, uint Triangle)
{
    return uint2(Slot + 1, Triangle | (Draw.Pass == 2 ? SecondPassBit : 0));
}

[shader("fragment")]
uint2 FragmentMain(FVisibleVertex Input, uint Triangle : SV_PrimitiveID) : SV_Target
{
    return PackPixel(Input.Slot, Triangle);
}

struct FMaskedVertex
{
    FVisibleVertex Vertex;
    float2 TextureCoordinate : TEXCOORD0;
};

[shader("vertex")]
FMaskedVertex MaskedVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    FMaskedVertex Output;
    Output.Vertex = VertexMain(Input.Position, Slot);
    Output.TextureCoordinate = Input.TextureCoordinate;
    return Output;
}

// The same for materials that cut out pixels
[shader("fragment")]
uint2 MaskedMain(FMaskedVertex Input, uint Triangle : SV_PrimitiveID) : SV_Target
{
    const FSection Section = Draw.Sections[Draw.Visible[Input.Vertex.Slot]];
    const FMaterial Material = Draw.Materials[Section.Material];
    const float2 Coordinate =
        CellCoordinate(Input.TextureCoordinate, Material, Draw.Primitives[Section.Primitive].Cell);
    const float Alpha =
        WrappedTextures[NonUniformResourceIndex(Material.BaseColorTexture)]
            .SampleGrad(Coordinate, ddx(Input.TextureCoordinate) * Material.Tiling, ddy(Input.TextureCoordinate) * Material.Tiling)
            .a;
    if (IsCutOut(Material, Alpha))
    {
        discard;
    }
    return PackPixel(Input.Vertex.Slot, Triangle);
}

// Three corners that cover the picture
[shader("vertex")]
float4 ResolveVertexMain(uint Corner : SV_VertexID) : SV_Position
{
    return float4(Corner == 1 ? 3.0 : -1.0, Corner == 2 ? 3.0 : -1.0, 0.0, 1.0);
}

// The surface that a pixel of the visibility buffer shows
struct FShownPixel
{
    FSurfacePoint Point;
    FSurfaceChange Change;
    FPixelSource Source;
    bool bFrontFace;
};

float2 ReadTwo(float* Numbers, uint First)
{
    return float2(Numbers[First], Numbers[First + 1]);
}

float3 ReadThree(float* Numbers, uint First)
{
    return float3(Numbers[First], Numbers[First + 1], Numbers[First + 2]);
}

// What the pixel with its middle at Pixel shows, as PackPixel wrote it; 0 where it shows no mesh. An entry
// gives such a pixel the color that the picture was cleared to. It must not drop it: with a discard here
// a driver still made the reads that follow, of a slot that does not exist, and lost the device
uint2 GetPacked(float2 Pixel)
{
    return NumberImages[Draw.Shown].Load(int3(int2(Pixel), 0)).xy;
}

// The surface that the pixel with its middle at Pixel shows, by its GetPacked, which must not be 0
FShownPixel FindSurface(float2 Pixel, uint2 Packed)
{
    FShownPixel Shown;
    Shown.Source.Slot = Packed.x - 1;
    Shown.Source.Triangle = Packed.y & ~SecondPassBit;
    Shown.Source.bSecondPass = (Packed.y & SecondPassBit) != 0;
    const uint SectionIndex = Draw.Visible[Shown.Source.Slot];
    const FSection Section = Draw.Sections[SectionIndex];
    const FPrimitive Primitive = Draw.Primitives[Section.Primitive];
    const FMeshSource Source = Draw.Sources[Section.Batch];

    // The corners of its triangle, on the picture seen from the pixel, so that a small one far away stays exact
    const uint First = GetFirstCorner(Shown.Source.Slot, Section, Shown.Source.Triangle);
    uint Corners[3];
    float3 Rests[3];
    float3 Places[3];
    float3 X;
    float3 Y;
    float3 W;
    const float2 Size = Draw.Scene.PictureSize;
    const float2 Middle = Pixel / Size * 2.0 - 1.0;

    // All of the mesh stands in the same gust
    FWind* Wind = Draw.Scene.Wind;
    const bool bSways = Sways(Primitive);
    FSway Sway = {};
    float Gust = 0.0;
    if (bSways)
    {
        Sway = Wind.Materials[Section.Material].Sway;
        Gust = GetGust(Primitive, Wind.Now);
    }
    for (uint Index = 0; Index < 3; ++Index)
    {
        Corners[Index] = Source.Indices[First + Index];
        Rests[Index] = PlacePoint(Primitive, Draw.Eye, ReadThree(Source.Positions, Corners[Index] * 3));
        Places[Index] = Rests[Index];
        if (bSways)
        {
            Places[Index] += GetSway(Primitive, Sway, Wind.Now, Gust, Draw.Eye, Rests[Index]).Offset;
        }
        const float4 Clip = Transform(Draw.Scene.ViewProjection, float4(Places[Index], 1.0));
        X[Index] = Clip.x - Middle.x * Clip.w;
        Y[Index] = Clip.y - Middle.y * Clip.w;
        W[Index] = Clip.w;
    }

    // How much each corner weighs, not yet made to add up to 1. It holds for corners behind the eye too
    const float3 Weights = cross(X, Y);
    const float3 WeightsAcrossX = cross(Y, W) * (2.0 / Size.x);
    const float3 WeightsAcrossY = cross(W, X) * (2.0 / Size.y);
    const float Sum = dot(Weights, 1.0);
    const float Scale = 1.0 / (Sum == 0.0 ? 1e-30 : Sum);
    const float3 Shares = Weights * Scale;
    const float3 SharesAcrossX = (WeightsAcrossX - Shares * dot(WeightsAcrossX, 1.0)) * Scale;
    const float3 SharesAcrossY = (WeightsAcrossY - Shares * dot(WeightsAcrossY, 1.0)) * Scale;

    // A mirrored mesh's triangles wind the other way. What shows one side shows its front, whatever the area of a
    // triangle seen edge on rounds to
    Shown.bFrontFace = Source.TwoSided == 0 || (Sum < 0.0) != ((Primitive.Flags & InstanceMirrored) != 0);
    FSurfacePoint Point = {};
    FSurfaceChange Change = {};
    Point.Pixel = Pixel;
    Point.Section = SectionIndex;
    Point.Stray = GetStray(Shown.Source.Slot);
    for (uint Corner = 0; Corner < 3; ++Corner)
    {
        const uint Place = Corners[Corner] * AttributeSize;
        const float2 Coordinate = ReadTwo(Source.Attributes, Place + 7);
        const float Share = Shares[Corner];
        Point.WorldPosition += Places[Corner] * Share;
        Point.RestPosition += Rests[Corner] * Share;
        Point.Normal += ReadThree(Source.Attributes, Place) * Share;
        Point.Tangent += float4(ReadThree(Source.Attributes, Place + 3), Source.Attributes[Place + 6]) * Share;
        Point.TextureCoordinate += Coordinate * Share;
        if (Source.LastPositions != nullptr)
        {
            Point.LastPlace += ReadThree(Source.LastPositions, Corners[Corner] * 3) * Share;
        }
        Change.CoordinateAcrossX += Coordinate * SharesAcrossX[Corner];
        Change.CoordinateAcrossY += Coordinate * SharesAcrossY[Corner];
        Change.PositionAcrossX += Places[Corner] * SharesAcrossX[Corner];
        Change.PositionAcrossY += Places[Corner] * SharesAcrossY[Corner];
    }
    Point.Normal = PlaceNormal(Primitive, Point.Normal);
    Point.Tangent.xyz = PlaceVector(Primitive, Point.Tangent.xyz);
    if (bSways)
    {
        const FSwayed Swayed = GetSway(Primitive, Sway, Wind.Now, Gust, Draw.Eye, Point.RestPosition);
        Point.Gust = Gust;
        Point.Swayed = Swayed.Offset;
        Point.Normal = TurnSwayed(Swayed, Point.Normal);
        Point.Tangent.xyz = TurnSwayed(Swayed, Point.Tangent.xyz);
    }
    Shown.Point = Point;
    Shown.Change = Change;
    return Shown;
}

// The lit scene
[shader("fragment")]
float4 ResolveMain(float4 Place : SV_Position) : SV_Target
{
    const uint2 Packed = GetPacked(Place.xy);
    if (Packed.x == 0)
    {
        return float4(0.0);
    }
    const FShownPixel Shown = FindSurface(Place.xy, Packed);
    return Lit(EvaluateSurface(Shown.Point, Shown.Change, Shown.bFrontFace, false));
}

// The lit scene, and how far each pixel moved
struct FMovingPixel
{
    float4 Light : SV_Target0;
    float2 Velocity : SV_Target1;
};

// The lit scene of a view whose edges are smoothed
[shader("fragment")]
FMovingPixel MovingResolveMain(float4 Place : SV_Position)
{
    FMovingPixel Pixel = {};
    const uint2 Packed = GetPacked(Place.xy);
    if (Packed.x == 0)
    {
        return Pixel;
    }
    const FShownPixel Shown = FindSurface(Place.xy, Packed);
    Pixel.Light = Lit(EvaluateSurface(Shown.Point, Shown.Change, Shown.bFrontFace, false));
    Pixel.Velocity = GetOwnVelocity(Shown.Point);
    return Pixel;
}

// The view the scene's constants name, in place of the lit scene
[shader("fragment")]
float4 DebugResolveMain(float4 Place : SV_Position) : SV_Target
{
    const uint2 Packed = GetPacked(Place.xy);
    if (Packed.x == 0)
    {
        return float4(0.0);
    }
    const FShownPixel Shown = FindSurface(Place.xy, Packed);
    return GetDebugLight(Shown.Point, Shown.Change, Shown.Source, Shown.bFrontFace, false);
}
