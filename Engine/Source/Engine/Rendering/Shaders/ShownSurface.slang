// The surface that a pixel of the visibility buffer shows, found from the triangle that the buffer names
module ShownSurface;

import Common;
import Instance;
import Lighting;
import MeshSurface;
import Wind;

// Set in the second number of a pixel that occlusion culling's second pass drew
public static const uint SecondPassBit = 1u << 31;

// What a pixel shows: its slot counted from 1, as 0 is no mesh, and its triangle's number in the draw
public uint2 PackPixel(uint Slot, uint Triangle)
{
    return uint2(Slot + 1, Triangle | (Draw.Pass == 2 ? SecondPassBit : 0));
}

// The surface that a pixel of the visibility buffer shows
public struct FShownPixel
{
    public FSurfacePoint Point;
    public FSurfaceChange Change;
    public FPixelSource Source;
    public bool bFrontFace;
};

float2 ReadTwo(float* Numbers, uint First)
{
    return float2(Numbers[First], Numbers[First + 1]);
}

float3 ReadThree(float* Numbers, uint First)
{
    return float3(Numbers[First], Numbers[First + 1], Numbers[First + 2]);
}

// What the pixel with its middle at Pixel shows, as Visibility.slang wrote it; 0 where it shows no mesh. An entry
// gives such a pixel the color that the picture was cleared to. It must not drop it: with a discard here
// a driver still made the reads that follow, of a slot that does not exist, and lost the device
public uint2 GetPacked(float2 Pixel)
{
    return NumberImages[Draw.Shown].Load(int3(int2(Pixel), 0)).xy;
}

// The shader of the graph that made the material of a pixel, by its GetPacked, which must not be 0; 0 for a material without one
public uint GetGraph(uint2 Packed)
{
    return Draw.Materials[Draw.Sections[Draw.Visible[Packed.x - 1]].Material].Graph;
}

// The surface that the pixel with its middle at Pixel shows, by its GetPacked, which must not be 0
public FShownPixel FindSurface(float2 Pixel, uint2 Packed)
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

    // The same moves all of the mesh
    FWind* Wind = Draw.Scene.Wind;
    const bool bSways = Sways(Primitive);
    FSway Sway = {};
    FSwayForce Force = {};
    if (bSways)
    {
        Sway = Wind.Sways[Section.Batch];
        Force = Wind.Forces[Section.Primitive];
    }
    for (uint Index = 0; Index < 3; ++Index)
    {
        Corners[Index] = Source.Indices[First + Index];
        Rests[Index] = PlacePoint(Primitive, Draw.Eye, ReadThree(Source.Positions, Corners[Index] * 3));
        Places[Index] = Rests[Index];
        if (bSways)
        {
            Places[Index] += GetSway(Primitive, Sway, Wind.Now, Force, Draw.Eye, Rests[Index]).Offset;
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
        const FSwayed Swayed = GetSway(Primitive, Sway, Wind.Now, Force, Draw.Eye, Point.RestPosition);
        Point.Swayed = Swayed.Offset;
        Point.Normal = TurnSwayed(Swayed, Point.Normal);
        Point.Tangent.xyz = TurnSwayed(Swayed, Point.Tangent.xyz);
    }
    Shown.Point = Point;
    Shown.Change = Change;
    return Shown;
}
