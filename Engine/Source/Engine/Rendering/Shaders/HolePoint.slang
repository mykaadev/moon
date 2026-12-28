// The points of a mesh whose material's graph cuts holes, from the shaders that place it to those that the graph wrote
module HolePoint;

import Instance;

public struct FHolePoint
{
    public float2 TextureCoordinate : TEXCOORD0;

    // Where it would be without wind, relative to the eye, and the way that the surface faces
    public float3 RestPosition : RESTPOSITION;
    public float3 Normal : NORMAL;

    // Its section, and its place in the list that is drawn
    public nointerpolation uint Section : SECTION;
    public nointerpolation uint Slot : SLOT;
};

// The point at the corner Input of Primitive, which Section places
public FHolePoint MakeHolePoint(FPrimitive Primitive, float3 Eye, FVertexInput Input, uint Section, uint Slot)
{
    FHolePoint Point;
    Point.TextureCoordinate = Input.TextureCoordinate;
    Point.RestPosition = PlacePoint(Primitive, Eye, Input.Position);
    Point.Normal = PlaceNormal(Primitive, Input.Normal);
    Point.Section = Section;
    Point.Slot = Slot;
    return Point;
}
