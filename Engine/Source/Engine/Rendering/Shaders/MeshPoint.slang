// The points of a mesh that is drawn right into the picture
module MeshPoint;

import Common;
import Instance;
import MeshSurface;
import SeeThrough;
import Wind;

public struct FVertexOutput
{
    public float4 Position : SV_Position;
    public float3 WorldPosition : POSITION;
    public float3 Normal : NORMAL;
    public float2 TextureCoordinate : TEXCOORD0;
    public float4 Tangent : TANGENT;
    public nointerpolation uint Instance : INSTANCE;

    // For a mesh that follows a pose: where the vertex was in the frame before, in the mesh's own space
    public float3 LastPlace : LASTPLACE;

    // Where it would be without wind
    public float3 RestPosition : RESTPOSITION;

    // How far it may lie from the full mesh, in centimeters
    public nointerpolation float Stray : STRAY;
};

// The point of the surface that Input is at
public FSurfacePoint GetPoint(FVertexOutput Input)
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
    Point.Swayed = float3(0.0);
    const FSection Section = Draw.Sections[Input.Instance];
    const FPrimitive Primitive = Draw.Primitives[Section.Primitive];
    if (Sways(Primitive))
    {
        FWind* Wind = Draw.Scene.Wind;
        Point.Swayed = GetSway(Primitive, Wind.Sways[Section.Batch], Wind.Now, Wind.Forces[Section.Primitive], Draw.Eye, Input.RestPosition).Offset;
    }
    return Point;
}

// How the point of Input changes toward its neighbor pixels
public FSurfaceChange GetChange(FVertexOutput Input)
{
    FSurfaceChange Change;
    Change.CoordinateAcrossX = ddx(Input.TextureCoordinate);
    Change.CoordinateAcrossY = ddy(Input.TextureCoordinate);
    Change.PositionAcrossX = ddx(Input.WorldPosition);
    Change.PositionAcrossY = ddy(Input.WorldPosition);
    return Change;
}

// While only the glass behind water is drawn, leaves out its pixel at Position when no water lies in front of it
public void KeepBehindWater(float4 Position)
{
    if (Draw.BehindWater != 0
        && DepthMaps[NonUniformResourceIndex(Draw.Scene.WaterDepth)].Load(int3(int2(Position.xy), 0)) <= Position.z)
    {
        discard;
    }
}

// What glass adds to a pixel, and how much of it stays
public struct FGlassPixel
{
    [[vk::location(0), vk::index(0)]]
    public float4 Added : SV_Target0;
    [[vk::location(0), vk::index(1)]]
    public float4 Kept : SV_Target1;
};

// What a pixel gets from glass with Light
public FGlassPixel PackGlass(FGlassLight Light)
{
    // What it keeps out it covers, which counts where nothing lies behind it
    const float Kept = saturate(dot(Light.Kept, float3(1.0 / 3.0)));
    FGlassPixel Pixel;
    Pixel.Added = float4(Light.Added, 1.0 - Kept);
    Pixel.Kept = float4(Light.Kept, Kept);
    return Pixel;
}
