// The visibility buffer: meshes write which triangle each pixel shows, and one pass over the picture then works out
// the surface and the light of each pixel once, however many triangles were drawn over it

import Common;
import GraphPixels;
import HolePoint;
import Instance;
import Lighting;
import MeshSurface;
import ShownSurface;
import Wind;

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
    const float3 Place = SwayPlace(Draw.Scene.Wind, Primitive, Section.Primitive, Section.Batch, Draw.Eye,
                                   PlacePoint(Primitive, Draw.Eye, Position));
    Output.Position = Transform(Draw.Scene.ViewProjection, float4(Place, 1.0));
    Output.Slot = Slot;
    return Output;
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

// A point of a mesh whose material's graph cuts holes
struct FHoleVertex
{
    float4 Position : SV_Position;
    FHolePoint Hole;
};

[shader("vertex")]
FHoleVertex HoleVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    const uint Index = Draw.Visible[Slot];
    FHoleVertex Output;
    Output.Position = VertexMain(Input.Position, Slot).Position;
    Output.Hole = MakeHolePoint(Draw.Primitives[Draw.Sections[Index].Primitive], Draw.Eye, Input, Index, Slot);
    return Output;
}

// Three corners that cover the picture
[shader("vertex")]
float4 ResolveVertexMain(uint Corner : SV_VertexID) : SV_Position
{
    return float4(Corner == 1 ? 3.0 : -1.0, Corner == 2 ? 3.0 : -1.0, 0.0, 1.0);
}

// True in the pipelines for views that show a material made of nodes, whose pixels are worked out already
[[vk::constant_id(1)]]
const bool bHasGraphs = false;

// Finds the light and the movement of a pixel that shows such a material, by its GetPacked; false for any other
bool FindGraphLight(float2 Pixel, uint2 Packed, out float3 Light, out float2 Velocity)
{
    Light = 0.0;
    Velocity = 0.0;
    if (!bHasGraphs || GetGraph(Packed) == 0)
    {
        return false;
    }
    ReadPixelLight(GetPixelLight(Draw.Graphs, uint2(Pixel), Draw.Scene.PictureSize), Light, Velocity);
    return true;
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
    float3 Light;
    float2 Velocity;
    if (FindGraphLight(Place.xy, Packed, Light, Velocity))
    {
        return float4(Light, 1.0);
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
    float3 Light;
    float2 Velocity;
    if (FindGraphLight(Place.xy, Packed, Light, Velocity))
    {
        Pixel.Light = float4(Light, 1.0);
        Pixel.Velocity = Velocity;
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
    float3 Light;
    float2 Velocity;
    if (FindGraphLight(Place.xy, Packed, Light, Velocity))
    {
        return float4(Light, 1.0);
    }
    const FShownPixel Shown = FindSurface(Place.xy, Packed);
    return GetDebugLight(Shown.Point, Shown.Change, Shown.Source, Shown.bFrontFace, false);
}
