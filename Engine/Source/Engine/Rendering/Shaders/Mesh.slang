// Meshes drawn with instance transforms and materials, lit in physical units as they are drawn

import Common;
import DebugViews;
import Instance;
import Lighting;
import MeshSurface;
import SeeThrough;
import Wind;

struct FVertexOutput
{
    float4 Position : SV_Position;
    float3 WorldPosition : POSITION;
    float3 Normal : NORMAL;
    float2 TextureCoordinate : TEXCOORD0;
    float4 Tangent : TANGENT;
    nointerpolation uint Instance : INSTANCE;

    // For a mesh that follows a pose: where the vertex was in the frame before, in the mesh's own space
    float3 LastPlace : LASTPLACE;

    // Where it would be without wind
    float3 RestPosition : RESTPOSITION;

    // How far it may lie from the full mesh, in centimeters
    nointerpolation float Stray : STRAY;
};

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID, uint Vertex : SV_VulkanVertexID)
{
    FVertexOutput Output;
    const uint Index = Draw.Visible[Slot];
    const FPrimitive Primitive = Draw.Primitives[Draw.Sections[Index].Primitive];
    const float3 Rest = PlacePoint(Primitive, Draw.Eye, Input.Position);
    FSwayed Swayed = {};
    if (Sways(Primitive))
    {
        FWind* Wind = Draw.Scene.Wind;
        Swayed = GetSway(Primitive, Wind.Materials[Draw.Sections[Index].Material].Sway, Wind.Now, GetGust(Primitive, Wind.Now),
                         Draw.Eye, Rest);
    }
    const float3 World = Rest + Swayed.Offset;
    Output.Position = Transform(Draw.Scene.ViewProjection, float4(World, 1.0));
    Output.WorldPosition = World;
    Output.RestPosition = Rest;

    // Tangents lie along the surface and follow the transform as they are
    Output.Normal = PlaceNormal(Primitive, Input.Normal);
    Output.Tangent = float4(PlaceVector(Primitive, Input.Tangent.xyz), Input.Tangent.w);
    if (Swayed.Angle > 0.0)
    {
        Output.Normal = TurnSwayed(Swayed, Output.Normal);
        Output.Tangent.xyz = TurnSwayed(Swayed, Output.Tangent.xyz);
    }
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Instance = Index;
    Output.Stray = GetStray(Slot);
    Output.LastPlace = float3(0.0);
    const FMeshSource Source = Draw.Sources[Draw.Sections[Index].Batch];
    if (Source.LastPositions != nullptr)
    {
        // The vertex is counted from the start of the page
        const uint First = (Vertex - Source.FirstVertex) * 3;
        Output.LastPlace =
            float3(Source.LastPositions[First], Source.LastPositions[First + 1], Source.LastPositions[First + 2]);
    }
    return Output;
}

// The point of the surface that Input is at
FSurfacePoint GetPoint(FVertexOutput Input)
{
    FSurfacePoint Point;
    Point.Pixel = Input.Position.xy;
    Point.WorldPosition = Input.WorldPosition;
    Point.Normal = Input.Normal;
    Point.TextureCoordinate = Input.TextureCoordinate;
    Point.Tangent = Input.Tangent;
    Point.Section = Input.Instance;
    Point.LastPlace = Input.LastPlace;
    Point.RestPosition = bWindBlows ? Input.RestPosition : Input.WorldPosition;
    Point.Stray = Input.Stray;
    Point.Gust = 0.0;
    Point.Swayed = float3(0.0);
    const FSection Section = Draw.Sections[Input.Instance];
    const FPrimitive Primitive = Draw.Primitives[Section.Primitive];
    if (Sways(Primitive))
    {
        FWind* Wind = Draw.Scene.Wind;
        Point.Gust = GetGust(Primitive, Wind.Now);
        Point.Swayed = GetSway(Primitive, Wind.Materials[Section.Material].Sway, Wind.Now, Point.Gust, Draw.Eye, Input.RestPosition).Offset;
    }
    return Point;
}

// How the point of Input changes toward its neighbor pixels
FSurfaceChange GetChange(FVertexOutput Input)
{
    FSurfaceChange Change;
    Change.CoordinateAcrossX = ddx(Input.TextureCoordinate);
    Change.CoordinateAcrossY = ddy(Input.TextureCoordinate);
    Change.PositionAcrossX = ddx(Input.WorldPosition);
    Change.PositionAcrossY = ddy(Input.WorldPosition);
    return Change;
}

// Input's surface; bMasked cuts pixels below the alpha cutoff
FSurface GetSurface(FVertexOutput Input, bool bFrontFace, bool bMasked)
{
    return EvaluateSurface(GetPoint(Input), GetChange(Input), bFrontFace, bMasked);
}

// The lit scene, and how far each pixel moved
struct FMovingPixel
{
    float4 Light : SV_Target0;
    float2 Velocity : SV_Target1;
};

// The lit scene of a view whose edges are smoothed
[shader("fragment")]
FMovingPixel MovingMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)
{
    FMovingPixel Pixel;
    Pixel.Light = Lit(GetSurface(Input, bFrontFace, false));
    Pixel.Velocity = GetOwnVelocity(GetPoint(Input));
    return Pixel;
}

// The same for materials that cut out pixels
[shader("fragment")]
FMovingPixel MovingMaskedMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)
{
    FMovingPixel Pixel;
    Pixel.Light = Lit(GetSurface(Input, bFrontFace, true));
    Pixel.Velocity = GetOwnVelocity(GetPoint(Input));
    return Pixel;
}

// The lit scene
[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return Lit(GetSurface(Input, bFrontFace, false));
}

// The lit scene, for materials that cut out pixels
[shader("fragment")]
float4 MaskedMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return Lit(GetSurface(Input, bFrontFace, true));
}

// Water, over what lies behind it
[shader("fragment")]
float4 WaterMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return LitWater(GetPoint(Input), GetChange(Input), bFrontFace);
}

// Water in a view whose edges are smoothed
[shader("fragment")]
FMovingPixel MovingWaterMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)
{
    FMovingPixel Pixel;
    Pixel.Light = LitWater(GetPoint(Input), GetChange(Input), bFrontFace);
    Pixel.Velocity = GetOwnVelocity(GetPoint(Input));
    return Pixel;
}

// What glass adds to a pixel, and how much of it stays
struct FGlassPixel
{
    [[vk::location(0), vk::index(0)]]
    float4 Added : SV_Target0;
    [[vk::location(0), vk::index(1)]]
    float4 Kept : SV_Target1;
};

// Glass, over what lies behind it
[shader("fragment")]
FGlassPixel GlassMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)
{
    const FGlassLight Light = LitGlass(GetPoint(Input), GetChange(Input), bFrontFace);
    FGlassPixel Pixel;
    Pixel.Added = float4(Light.Added, 0.0);
    Pixel.Kept = float4(Light.Kept, 1.0);
    return Pixel;
}

// What the debug views read of a vertex
struct FDebugVertex
{
    FVertexOutput Vertex;

    // Its place in the list of visible sections
    nointerpolation uint Slot : SLOT;
};

[shader("vertex")]
FDebugVertex DebugVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID, uint Vertex : SV_VulkanVertexID)
{
    FDebugVertex Output;
    Output.Vertex = VertexMain(Input, Slot, Vertex);
    Output.Slot = Slot;
    return Output;
}

// The view the scene's constants name, in place of the lit scene. Cut-out pixels stay cut out
[shader("fragment")]
float4 FragmentDebug(FDebugVertex Debug, uint Triangle : SV_PrimitiveID, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    FPixelSource Source;
    Source.Slot = Debug.Slot;
    Source.Triangle = Triangle;
    Source.bSecondPass = Draw.Pass == 2;
    return GetDebugLight(GetPoint(Debug.Vertex), GetChange(Debug.Vertex), Source, bFrontFace, true);
}
