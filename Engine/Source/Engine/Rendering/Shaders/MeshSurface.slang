// The surface of a mesh at one pixel, however the pixel was found: its material, its light, how far it moved, and
// what the view modes show of it
module MeshSurface;

import Common;
import Culling;
import DebugViews;
import GraphPixels;
import GridPattern;
import Instance;
import LightGrid;
import Lighting;
import ShadowPages;
import Wind;

// Where one batch's triangles are in GPU memory
public struct FMeshSource
{
    // Its page's indices, each counted from the mesh's first vertex
    public uint* Indices;

    // From the mesh's first vertex on: three numbers for each position, and AttributeSize for the rest
    public float* Positions;
    public float* Attributes;

    // The positions of the frame before; null for a mesh that follows no pose
    public float* LastPositions;

    // Its first index in the page
    public uint FirstIndex;

    // 1 when its material shows both sides of each triangle
    public uint TwoSided;

    // The mesh's first vertex in the page
    public uint FirstVertex;
    uint Unused;
};

// How many numbers a vertex has besides its position: the normal, the tangent, its sign and the texture coordinate
public static const uint AttributeSize = 9;

public struct FMeshConstants
{
    public FSceneConstants* Scene;
    public FExposure* Exposure;
    public FPrimitive* Primitives;
    public FSection* Sections;

    // The sections each draw shows, after culling
    public uint* Visible;

    // Every mesh's materials, by slot
    public FMaterial* Materials;

    // The eye, relative to the world's origin, and the frame's number
    public float3 Eye;
    public uint Frame;

    // 2 while drawing what occlusion culling's second pass found, else 0 or 1
    public uint Pass;

    // The image of what each pixel shows, which the resolve reads
    public uint Shown;

    // By batch: the draw of its sections
    public FBatchDraw* Batches;

    // The clusters drawn, which the debug views read; null when no mesh is drawn in clusters
    public FClusterWork* Clusters;

    // The primitives sent this frame as they were before it, by number; the others are old
    public FPrimitive* LastPrimitives;

    // By batch: where its triangles are, for what finds them by number
    public FMeshSource* Sources;

    // The pixels that show materials made of nodes, and the graph whose shader runs, counted from 1; null without any
    public FGraphPixels* Graphs;
    public uint Graph;

    // 1 while only the glass is drawn that lies behind water, which comes over it
    public uint BehindWater;
};

[[vk::push_constant]]
public ConstantBuffer<FMeshConstants> Draw;

// The velocity of a pixel that last frame could not see
static const float NeverSeen = 30000.0;

// A point of a mesh's surface at the middle of a pixel
public struct FSurfacePoint
{
    // The pixel's middle on the picture
    public float2 Pixel;

    // The point relative to the eye, and what its triangle's corners say there
    public float3 WorldPosition;
    public float3 Normal;
    public float2 TextureCoordinate;
    public float4 Tangent;

    // The section it is part of
    public uint Section;

    // For a mesh that follows a pose: where the point was in the frame before, in the mesh's own space
    public float3 LastPlace;

    // Where the point would be without wind, relative to the eye
    public float3 RestPosition;

    // How far the wind moves RestPosition. WorldPosition may lie beside that, as triangles stay flat where the surface would bend
    public float3 Swayed;

    // How far it may lie from the full mesh, in centimeters
    public float Stray;
};

// How a point of a surface changes from one pixel to the next, to the right and down
public struct FSurfaceChange
{
    public float2 CoordinateAcrossX;
    public float2 CoordinateAcrossY;
    public float3 PositionAcrossX;
    public float3 PositionAcrossY;
};

// Which triangle a pixel shows
public struct FPixelSource
{
    // Its place in the list of visible sections, and the triangle's number in its draw
    public uint Slot;
    public uint Triangle;

    // Whether occlusion culling's second pass drew it
    public bool bSecondPass;
};

// One of the material's images at Coordinate, with the pixel change taken before any branch
public float4 SampleImage(uint Texture, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    return WrappedTextures[NonUniformResourceIndex(Texture)].SampleGrad(Coordinate, AcrossX, AcrossY);
}

// The normal tilted by the material's normal image, which stores red and green only
float3 MappedNormal(FSurfacePoint Input, FMaterial Material, bool bMirrored, float2 Coordinate,
                    float2 AcrossX, float2 AcrossY, float3 Normal, float3 PositionAcrossX, float3 PositionAcrossY)
{
    if (Material.NormalTexture == 0)
    {
        return Normal;
    }
    const float2 Tilt = SampleImage(Material.NormalTexture, Coordinate, AcrossX, AcrossY).rg * 2.0 - 1.0;
    const float Up = sqrt(saturate(1.0 - dot(Tilt, Tilt)));
    return BentNormal(Input, bMirrored, AcrossX, AcrossY, Normal, PositionAcrossX, PositionAcrossY,
                      float3(Tilt * Material.NormalScale, Up));
}

// The normal bent by Tilt: how far to the right and up of the texture, and how far away from the surface
public float3 BentNormal(FSurfacePoint Input, bool bMirrored, float2 AcrossX, float2 AcrossY, float3 Normal,
                         float3 PositionAcrossX, float3 PositionAcrossY, float3 Tilt)
{
    const float3 Along = Input.Tangent.xyz - Normal * dot(Normal, Input.Tangent.xyz);
    if (dot(Along, Along) < 1e-12)
    {
        // A mesh without tangents finds them from the texture coordinate
        return TiltedNormal(Normal, PositionAcrossX, PositionAcrossY, AcrossX, AcrossY, Tilt.xy);
    }
    const float3 Tangent = normalize(Along);
    const float3 Bitangent = ((Input.Tangent.w < 0.0) != bMirrored ? -1.0 : 1.0) * cross(Normal, Tangent);
    return normalize(Tangent * Tilt.x + Bitangent * Tilt.y + Normal * Tilt.z);
}

// The normal tilted by Tilt along a frame from the texture coordinate
public float3 TiltedNormal(float3 Normal, float3 PositionAcrossX, float3 PositionAcrossY, float2 AcrossX,
                           float2 AcrossY, float2 Tilt)
{
    // The surface directions in which U and V grow, from how position and coordinate change
    const float3 PerpendicularY = cross(PositionAcrossY, Normal);
    const float3 PerpendicularX = cross(Normal, PositionAcrossX);
    const float3 AlongU = PerpendicularY * AcrossX.x + PerpendicularX * AcrossY.x;
    const float3 AlongV = PerpendicularY * AcrossX.y + PerpendicularX * AcrossY.y;
    const float Longest = max(dot(AlongU, AlongU), dot(AlongV, AlongV));
    if (Longest < 1e-20)
    {
        return Normal;
    }
    const float Scale = rsqrt(Longest);
    const float Up = sqrt(saturate(1.0 - dot(Tilt, Tilt)));

    // An image's green points to its top, where V shrinks
    return normalize(AlongU * (Scale * Tilt.x) - AlongV * (Scale * Tilt.y) + Normal * Up);
}

// The most layers a material has, and the most that show at one point
static const uint MaxLayers = 16;
static const uint MaxShown = 4;

// How much a surface faces along an axis before a layer is seen from there, from 0 to 1
static const float FacingShown = 0.55;

// The layers that show at a point, and the share of each
struct FLayerMix
{
    uint4 Layers;
    float4 Shares;
};

// Where a point lies on its mesh, for images that are seen from the side
struct FLayerPlace
{
    // How much the images show from above, along the texture coordinates
    float Above;

    // The two sides, facing along X and along Y: how much each shows, the point on it in centimeters, and how that changes
    float2 Beside;
    float2 Points[2];
    float2 AcrossX[2];
    float2 AcrossY[2];

    // The world directions of the mesh's axes
    float3 Ways[3];
};

// What a layer's images say at a point
struct FLayerSample
{
    float3 Color;

    // Occlusion, roughness, metalness and height
    float4 Packed;

    // How the normal tilts along the texture coordinates, and in the world
    float2 Tilt;
    float3 Bend;
};

// How much of each layer of Material shows at Coordinate: the four that show most
FLayerMix FindLayers(FMaterial Material, uint Slot, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    // The weights first, then the paint, which covers them by its own sum. Without weights, the first layer shows
    const uint Count = min(Material.LayerCount, MaxLayers);
    const float2 PaintSize = float2(Material.PaintColumns, Material.PaintRows);
    const float2 PaintScale = select(PaintSize > 1.0, (PaintSize - 1.0) / PaintSize, 1.0);
    const float2 PaintCoordinate = Coordinate * PaintScale + (1.0 - PaintScale) * 0.5;
    float4 Weights[MaxLayers / 4];
    float4 Paint[MaxLayers / 4];
    float Total = 0.0;
    float Painted = 0.0;
    uint First;
    for (First = 0; First < Count; First += 4)
    {
        const FMaterial Group = Draw.Materials[Slot + 1 + First];
        const float4 Used = select(uint4(0, 1, 2, 3) < Count - First, 1.0, 0.0);
        const uint Texture = First == 0 ? Material.LayerWeightsTexture : Group.LayerWeightsTexture;
        float4 Under = 0.0;
        if (Texture != 0)
        {
            Under = SampleImage(Texture, Coordinate, AcrossX, AcrossY) * Used;
        }
        Under.x += First == 0 ? 1e-4 : 0.0;
        float4 Over = 0.0;
        if (Group.PaintTexture != 0)
        {
            Over = SampleImage(Group.PaintTexture, PaintCoordinate, AcrossX, AcrossY) * Used;
        }
        Weights[First / 4] = Under;
        Paint[First / 4] = Over;
        Total += dot(Under, 1.0);
        Painted += dot(Over, 1.0);
    }
    const float Left = saturate(1.0 - Painted) / Total;
    const float Kept = 1.0 / max(Painted, 1.0);
    FLayerMix Mix;
    Mix.Layers = uint4(0, 1, 2, 3);
    Mix.Shares = Weights[0] * Left + Paint[0] * Kept;
    if (Count <= MaxShown)
    {
        return Mix;
    }

    // The least of the four gives way to each that shows more
    for (First = 4; First < Count; First += 4)
    {
        const float4 Shares = Weights[First / 4] * Left + Paint[First / 4] * Kept;
        for (uint Index = 0; Index < 4; ++Index)
        {
            uint Least = Mix.Shares.x <= Mix.Shares.y ? 0 : 1;
            Least = Mix.Shares[Least] <= Mix.Shares.z ? Least : 2;
            Least = Mix.Shares[Least] <= Mix.Shares.w ? Least : 3;
            if (Shares[Index] > Mix.Shares[Least])
            {
                Mix.Shares[Least] = Shares[Index];
                Mix.Layers[Least] = First + Index;
            }
        }
    }
    Mix.Shares /= max(dot(Mix.Shares, 1.0), 1e-6);
    return Mix;
}

// Where Position lies on the mesh of Rows, whose grid starts at Corner, and from which sides it shows
FLayerPlace FindLayerPlace(float4 Rows[3], float3 Corner, float3 Position, float3 AcrossX, float3 AcrossY, float3 Normal)
{
    const float3 Origin = float3(Rows[0].w, Rows[1].w, Rows[2].w);
    FLayerPlace Place;
    float3 Point;
    float3 PointAcrossX;
    float3 PointAcrossY;
    float3 Facing;
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        const float3 Column = float3(Rows[0][Axis], Rows[1][Axis], Rows[2][Axis]);
        const float Length = max(length(Column), 1e-4);
        const float3 Way = Column / Length;
        Place.Ways[Axis] = Way;
        Point[Axis] = (dot(Way, Draw.Eye - Origin) + dot(Way, Position)) / Length - Corner[Axis];
        PointAcrossX[Axis] = dot(Way, AcrossX) / Length;
        PointAcrossY[Axis] = dot(Way, AcrossY) / Length;
        Facing[Axis] = max(abs(dot(Way, Normal)) - FacingShown, 0.0);
    }
    Facing /= dot(Facing, 1.0);
    Place.Above = Facing.z;
    Place.Beside = Facing.xy;

    // An image's top points up
    Place.Points[0] = float2(Point.y, -Point.z);
    Place.AcrossX[0] = float2(PointAcrossX.y, -PointAcrossX.z);
    Place.AcrossY[0] = float2(PointAcrossY.y, -PointAcrossY.z);
    Place.Points[1] = float2(Point.x, -Point.z);
    Place.AcrossX[1] = float2(PointAcrossX.x, -PointAcrossX.z);
    Place.AcrossY[1] = float2(PointAcrossY.x, -PointAcrossY.z);
    return Place;
}

// Adds what the images of Layer say at Coordinate to Sample, Weight of it; gives the tilt they store
float2 AddLayerImages(inout FLayerSample Sample, FMaterial Layer, float Weight, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    Sample.Color += Weight * SampleImage(Layer.BaseColorTexture, Coordinate, AcrossX, AcrossY).rgb;
    Sample.Packed += Weight * SampleImage(Layer.MetalRoughTexture, Coordinate, AcrossX, AcrossY);
    if (Layer.NormalTexture == 0)
    {
        return 0.0;
    }
    return Weight * (SampleImage(Layer.NormalTexture, Coordinate, AcrossX, AcrossY).rg * 2.0 - 1.0);
}

// What Layer shows at a point: from above along the texture coordinates, and from the side where it is steep
FLayerSample SampleLayer(FMaterial Layer, FLayerPlace Place, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    FLayerSample Sample;
    Sample.Color = 0.0;
    Sample.Packed = 0.0;
    Sample.Tilt = 0.0;
    Sample.Bend = 0.0;
    const bool bWraps = Layer.SideRepeatX > 0.0;
    const float Above = bWraps ? Place.Above : 1.0;
    if (Above > 0.0)
    {
        const float Tiling = Layer.Tiling;
        Sample.Tilt = AddLayerImages(Sample, Layer, Above, Coordinate * Tiling, AcrossX * Tiling, AcrossY * Tiling);
    }
    if (!bWraps)
    {
        return Sample;
    }
    for (int Side = 0; Side < 2; ++Side)
    {
        if (Place.Beside[Side] > 0.0)
        {
            const float Repeat = Side == 0 ? Layer.SideRepeatY : Layer.SideRepeatX;
            const float2 Tilt = AddLayerImages(Sample, Layer, Place.Beside[Side], Place.Points[Side] * Repeat,
                                               Place.AcrossX[Side] * Repeat, Place.AcrossY[Side] * Repeat);
            Sample.Bend += Place.Ways[1 - Side] * Tilt.x + Place.Ways[2] * Tilt.y;
        }
    }
    return Sample;
}

// Blends the layers after Material's slot into Surface, and tilts Normal by their normal images
float3 BlendLayers(inout FSurface Surface, FMaterial Material, uint Slot, FLayerPlace Place, float2 Coordinate,
                   FSurfaceChange Change, float3 Normal)
{
    const float2 AcrossX = Change.CoordinateAcrossX;
    const float2 AcrossY = Change.CoordinateAcrossY;
    const FLayerMix Mix = FindLayers(Material, Slot, Coordinate, AcrossX, AcrossY);
    FLayerSample Samples[MaxShown];
    float4 Shares = Mix.Shares;
    float4 Heights = 0.0;
    uint Index;
    for (Index = 0; Index < MaxShown; ++Index)
    {
        if (Shares[Index] > 0.0)
        {
            const FMaterial Layer = Draw.Materials[Slot + 1 + Mix.Layers[Index]];
            Samples[Index] = SampleLayer(Layer, Place, Coordinate, AcrossX, AcrossY);
            Heights[Index] = Shares[Index] + Samples[Index].Packed.a;
        }
    }
    if (Material.HeightBlend > 0.0)
    {
        // What stands out covers what lies lower, as stones do sand
        static const float Depth = 0.2;
        const float Top = max(max(Heights.x, Heights.y), max(Heights.z, Heights.w)) - Depth;
        const float4 Standing = max(Heights - Top, 0.0) * select(Shares > 0.0, 1.0, 0.0);
        Shares = lerp(Shares, Standing / dot(Standing, 1.0), Material.HeightBlend * saturate(Shares * 8.0));
        Shares /= dot(Shares, 1.0);
    }
    float3 Color = 0.0;
    float3 Packed = 0.0;
    float2 Tilt = 0.0;
    float3 Bend = 0.0;
    for (Index = 0; Index < MaxShown; ++Index)
    {
        if (Shares[Index] > 0.0)
        {
            const FMaterial Layer = Draw.Materials[Slot + 1 + Mix.Layers[Index]];
            const FLayerSample Sample = Samples[Index];
            const float Share = Shares[Index];
            Color += Share * Sample.Color * Layer.BaseColor.rgb;
            Packed.r += Share * (1.0 + Layer.OcclusionStrength * (Sample.Packed.r - 1.0));
            Packed.g += Share * Layer.Roughness * Sample.Packed.g;
            Packed.b += Share * Layer.Metallic * Sample.Packed.b;
            Tilt += Share * Layer.NormalScale * Sample.Tilt;
            Bend += Share * Layer.NormalScale * Sample.Bend;
        }
    }
    Surface.BaseColor *= Color;
    Surface.Occlusion *= Packed.r;
    Surface.Roughness *= Packed.g;
    Surface.Metallic *= Packed.b;
    if (any(Tilt != 0.0))
    {
        Normal = TiltedNormal(Normal, Change.PositionAcrossX, Change.PositionAcrossY, AcrossX, AcrossY, Tilt);
    }
    return any(Bend != 0.0) ? normalize(Normal + Bend) : Normal;
}

// Multiplies Surface's roughness, metalness, occlusion and emission by Material's images
void ReadMaterialImages(inout FSurface Surface, FMaterial Material, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    if (Material.MetalRoughTexture != 0)
    {
        const float3 Packed = SampleImage(Material.MetalRoughTexture, Coordinate, AcrossX, AcrossY).rgb;
        Surface.Roughness *= Packed.g;
        Surface.Metallic *= Packed.b;
    }
    if (Material.OcclusionTexture != 0)
    {
        const float Occlusion = SampleImage(Material.OcclusionTexture, Coordinate, AcrossX, AcrossY).r;
        Surface.Occlusion = 1.0 + Material.OcclusionStrength * (Occlusion - 1.0);
    }
    if (Material.EmissiveTexture != 0)
    {
        Surface.Emissive *= SampleImage(Material.EmissiveTexture, Coordinate, AcrossX, AcrossY).rgb;
    }
}

// How much of what lies behind Input's pixel its glass hides, from 0 to 1
public float GetOpacity(FSurfacePoint Input, FSurfaceChange Change)
{
    const FSection Section = Draw.Sections[Input.Section];
    const FMaterial Material = Draw.Materials[Section.Material];
    const float2 Coordinate = CellCoordinate(Input.TextureCoordinate, Material, Draw.Primitives[Section.Primitive].Cell);
    return Material.BaseColor.a * SampleImage(Material.BaseColorTexture, Coordinate, Change.CoordinateAcrossX * Material.Tiling,
                                              Change.CoordinateAcrossY * Material.Tiling).a;
}

// The surface of Input's instance at its pixel; bMasked cuts pixels below the alpha cutoff
public FSurface EvaluateSurface(FSurfacePoint Input, FSurfaceChange Change, bool bFrontFace, bool bMasked)
{
    const FSection Section = Draw.Sections[Input.Section];
    const FPrimitive Instance = Draw.Primitives[Section.Primitive];
    const FMaterial Material = Draw.Materials[Section.Material];
    const float2 Coordinate = CellCoordinate(Input.TextureCoordinate, Material, Instance.Cell);
    const float2 AcrossX = Change.CoordinateAcrossX * Material.Tiling;
    const float2 AcrossY = Change.CoordinateAcrossY * Material.Tiling;
    const float3 PositionAcrossX = Change.PositionAcrossX;
    const float3 PositionAcrossY = Change.PositionAcrossY;

    // Color images are sRGB textures, so their samples are already linear. Texture 0 is white
    const float4 Sampled = SampleImage(Material.BaseColorTexture, Coordinate, AcrossX, AcrossY);
    if (bMasked && IsCutOut(Material, Sampled.a))
    {
        discard;
    }
    FSurface Surface;
    const float3 VertexNormal = normalize(Input.Normal);
    Surface.Position = Input.WorldPosition;
    Surface.BaseColor = Sampled.rgb * Material.BaseColor.rgb;
    if (Material.Square > 0.0)
    {
        const float4 Line = UnpackColor(Material.LineColor);
        const float Cover = SurfaceGridCover(Instance.Rows, Draw.Batches[Section.Batch].Corner, Material.Square, Draw.Eye,
                                             Input.WorldPosition, PositionAcrossX, PositionAcrossY, VertexNormal);
        Surface.BaseColor = lerp(Surface.BaseColor, DisplayToLinear(Line.rgb), Cover * Line.a);
    }
    Surface.BaseColor *= Instance.Tint;
    Surface.Metallic = Material.Metallic;
    Surface.Roughness = Material.Roughness;
    Surface.Occlusion = 1.0;
    Surface.Emissive = Material.Emissive * Instance.EmissiveScale;
    ReadMaterialImages(Surface, Material, Coordinate, AcrossX, AcrossY);

    // A layered material blends its layers in, their normal maps along the texture coordinates
    const bool bMirrored = (Instance.Flags & InstanceMirrored) != 0;
    float3 Normal = MappedNormal(Input, Material, bMirrored, Coordinate, AcrossX, AcrossY, VertexNormal,
                                 PositionAcrossX, PositionAcrossY);
    if (Material.LayerCount != 0)
    {
        // With layers the material repeats once, so its coordinates are the mesh's
        const FLayerPlace Place = FindLayerPlace(Instance.Rows, Draw.Batches[Section.Batch].Corner, Input.WorldPosition,
                                                 PositionAcrossX, PositionAcrossY, VertexNormal);
        Normal = BlendLayers(Surface, Material, Section.Material, Place, Coordinate, Change, Normal);
    }

    SetNormals(Surface, Material, Normal, VertexNormal, bFrontFace);
    Surface.Stray = Input.Stray;
    return Surface;
}

// Gives Surface its normals. A back face, seen only on a two-sided material, turns them around, unless it is lit like the front
public void SetNormals(inout FSurface Surface, FMaterial Material, float3 Normal, float3 VertexNormal, bool bFrontFace)
{
    const bool bAsFront = bFrontFace || Material.BackAlike != 0;
    Surface.Normal = bAsFront ? Normal : -Normal;
    Surface.VertexNormal = bAsFront ? VertexNormal : -VertexNormal;
}

// Surface lit, as exposed scene light
public float4 Lit(FSurface Surface)
{
    return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}

// What the smoothing of edges needs to know of how Input's pixel moved: only a mesh sent this frame, or one in the
// wind, moved by itself
public float2 GetOwnVelocity(FSurfacePoint Input)
{
    const FPrimitive Primitive = Draw.Primitives[Draw.Sections[Input.Section].Primitive];
    return Primitive.UploadFrame == Draw.Frame || Sways(Primitive) ? GetVelocity(Input) : float2(OnlyViewMoved);
}

// How far what Input's pixel shows moved on the picture since last frame, in pixels
float2 GetVelocity(FSurfacePoint Input)
{
    const uint Index = Draw.Sections[Input.Section].Primitive;
    const FPrimitive Primitive = Draw.Primitives[Index];
    FSceneConstants* Scene = Draw.Scene;
    FPrimitive Placed = Primitive;
    float3 Before = Input.RestPosition;
    if (Primitive.UploadFrame == Draw.Frame)
    {
        // A record that another mesh had before says nothing of this one
        const FPrimitive Last = Draw.LastPrimitives[Index];
        if (Last.Id == Primitive.Id)
        {
            const bool bPosed = Draw.Sources[Draw.Sections[Input.Section].Batch].LastPositions != nullptr;
            Before = bPosed ? PlacePoint(Last, Draw.Eye, Input.LastPlace)
                            : MovePoint(Primitive, Last, Draw.Eye, Input.RestPosition);
            Placed = Last;
        }
    }
    if (Sways(Primitive))
    {
        const FSway Sway = Scene.Wind.Sways[Draw.Sections[Input.Section].Batch];

        // Its triangle lay as far beside the bent surface as now, and a gust hardly changes from one frame to the next
        const float3 Beside = Input.WorldPosition - Input.RestPosition - Input.Swayed;
        FSwayForce Force = Scene.Wind.Forces[Index];
        const float3 HeldBefore = float3(Placed.Rows[0].w, Placed.Rows[1].w, Placed.Rows[2].w);
        const float3 SourcesBefore = GetSourcesAir(Scene.Wind.Last, HeldBefore) / UsualSpeed;
        if (HasGrid(Scene.Wind.Now))
        {
            // Nor does the way the air goes around what is solid
            const float3 Held = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w);
            Force.Air += SourcesBefore - GetSourcesAir(Scene.Wind.Now, Held) / UsualSpeed;
        }
        else
        {
            Force.Air = SourcesBefore;
        }
        Before += GetSway(Placed, Sway, Scene.Wind.Last, Force, Draw.Eye, Before).Offset + Beside;
    }
    const float4 Clip = Transform(Scene.LastViewProjection, float4(Before + Scene.EyeMoved, 1.0));
    if (Clip.w <= 0.0)
    {
        return float2(NeverSeen);
    }
    return Input.Pixel - Scene.Shift - (Clip.xy / Clip.w * 0.5 + 0.5) * Scene.PictureSize;
}

// Which level of shadow pages Position reads, and whether its page was drawn this frame
void FindShadow(float3 Position, inout FDebugPixel Pixel)
{
    FShadowPages* Pages = Draw.Scene.Shadows;
    if (Pages == nullptr || GetShadowDistance(Draw.Scene, Position) >= Draw.Scene.ShadowDistance)
    {
        return;
    }
    const uint Level = uint(GetShadowLevel(Pages, Position, Pages.State->Bias));
    const FShadowPlace Place = FindShadowPage(Pages, Level, Position);
    if (Place.Entry != 0)
    {
        Pixel.ShadowLevel = Place.Level;
        Pixel.ShadowPage = Place.Entry & 0xFFFu;
        Pixel.ShadowState = Place.Level != Level ? ShadowCoarser
                                                 : ((Place.Entry & ShadowEntryDrawn) != 0 ? ShadowRedrawn : ShadowKept);
    }
}

// Sets how often the triangles at Pixel were made simpler, and how many pixels they stray from the full mesh
void FindDetail(FSection Section, FPrimitive Primitive, uint Shown, inout FDebugPixel Pixel)
{
    const FBatchDraw Batch = Draw.Batches[Section.Batch];
    const float3 Axes = AxisLengths(Primitive);
    const float Scale = sqrt(max(Axes.x, max(Axes.y, Axes.z)));
    float Error = 0.0;
    float Distance = 0.0;
    Pixel.Level = 0;
    if (Shown != NoCluster)
    {
        // A cluster of the full mesh has no group and strays by nothing
        const uint Group = Batch.Clusters[Shown & ((1u << ClusterReasonShift) - 1)].Group;
        if (Group != NoGroup)
        {
            const FClusterGroup Finer = Batch.Groups[Group];
            Pixel.Level = Finer.LevelAndShown & 0xFF;
            Error = Finer.Error * Scale;
            Distance = length(PlacePoint(Primitive, Draw.Eye, Finer.Center)) - Finer.Radius * Scale;
        }
    }
    Pixel.DetailError = 0.0;
    if (Draw.Clusters != nullptr && Error > 0.0)
    {
        Pixel.DetailError =
            Error / max(Draw.Clusters.PixelBase + Draw.Clusters.PixelPerDistance * max(Distance, 0.0), 1e-9);
    }
}

// What the view Mode needs to know of Input's pixel, whose surface is Surface and whose triangle is Source
FDebugPixel MakeDebugPixel(
    FSurfacePoint Input, FSurfaceChange Change, FPixelSource Source, FSurface Surface, uint Mode)
{
    const FSection Section = Draw.Sections[Input.Section];
    const FPrimitive Instance = Draw.Primitives[Section.Primitive];
    const uint Shown = GetShownCluster(Source.Slot);
    FDebugPixel Pixel;
    Pixel.BaseColor = Surface.BaseColor;
    Pixel.Normal = Surface.Normal;
    Pixel.Shade = 0.35 + 0.65 * saturate(dot(Surface.Normal, normalize(Draw.Scene.Eye - Input.WorldPosition)));
    Pixel.Draw = Section.Batch;
    Pixel.Instance = Instance.Id;
    Pixel.Group = Mode == DebugSceneGroups ? Draw.Scene.SectionGroups[Input.Section] : 0;
    Pixel.bMoved = (Instance.Flags & InstanceMoved) != 0;
    Pixel.bUploaded = Instance.UploadFrame == Draw.Frame;
    Pixel.bSecondPass = Source.bSecondPass;
    Pixel.Triangle = Mode == DebugTriangles ? Section.Batch * 7919 + GetFirstCorner(Source.Slot, Section, Source.Triangle) : 0;

    // The mip level the sampler reads of the base color image, anisotropic filtering included
    Pixel.MipLevel = -1.0;
    const FMaterial Material = Draw.Materials[Section.Material];
    if (Mode == DebugMipLevels && Material.BaseColorTexture != 0)
    {
        Pixel.MipLevel = GetMipLevel(Material.BaseColorTexture, Change.CoordinateAcrossX * Material.Tiling,
                                     Change.CoordinateAcrossY * Material.Tiling);
    }
    Pixel.LightCount = FindLights(Draw.Scene.LightGrid, Input.WorldPosition).y;
    Pixel.bLightsFull = Pixel.LightCount >= Draw.Scene.LightGrid.MaxCellLights;
    FindDetail(Section, Instance, Shown, Pixel);
    Pixel.Speed = Mode == DebugVelocity ? length(GetVelocity(Input)) : 0.0;
    Pixel.Cluster = Shown == NoCluster ? NoCluster : Shown & ((1u << ClusterReasonShift) - 1);
    Pixel.ClusterReason = Shown >> ClusterReasonShift;
    Pixel.ShadowLevel = NoShadowLevel;
    Pixel.ShadowPage = 0;
    Pixel.ShadowState = ShadowNone;
    if (Mode == DebugShadowLevels || Mode == DebugShadowPages || Mode == DebugShadowUpdates)
    {
        FindShadow(Input.WorldPosition, Pixel);
    }
    return Pixel;
}

// The light that the view the scene's constants name shows of Input's pixel, in place of the lit scene
public float4 GetDebugLight(FSurfacePoint Input, FSurfaceChange Change, FPixelSource Source, bool bFrontFace, bool bMasked)
{
    return ShowSurface(Input, Change, Source, EvaluateSurface(Input, Change, bFrontFace, bMasked));
}

// The same for a surface that is known already
public float4 ShowSurface(FSurfacePoint Input, FSurfaceChange Change, FPixelSource Source, FSurface Surface)
{
    const uint Mode = Draw.Scene.ViewColor;
    if (Mode == DebugLighting)
    {
        // Every surface a fully rough middle gray that gives off nothing, so only the light differs
        Surface.BaseColor = float3(MiddleGray);
        Surface.Metallic = 0.0;
        Surface.Roughness = 1.0;
        Surface.Occlusion = 1.0;
        Surface.Emissive = float3(0.0);
        return Lit(Surface);
    }
    return float4(DebugColor(Mode, MakeDebugPixel(Input, Change, Source, Surface, Mode), Draw.Scene.Ramp), 1.0);
}

// The cluster that Slot of the visible list shows, among its section's, with why the camera culled it in the high
// bits; NoCluster for a mesh drawn whole and in a view that does not ask
uint GetShownCluster(uint Slot)
{
    // The clusters' places follow those of meshes drawn whole
    FClusterWork* Work = Draw.Clusters;
    return Work != nullptr && Work.Shown != nullptr && Slot >= Work.FirstVisible ? Work.Shown[Slot - Work.FirstVisible]
                                                                                : NoCluster;
}

// Where the corners of triangle Triangle of the draw of Slot, which shows Section, start among its mesh page's indices
public uint GetFirstCorner(uint Slot, FSection Section, uint Triangle)
{
    FClusterWork* Work = Draw.Clusters;
    const bool bCluster = Work != nullptr && Slot >= Work.FirstVisible;
    const uint First =
        bCluster ? Work.Places[Slot - Work.FirstVisible].FirstIndex : Draw.Sources[Section.Batch].FirstIndex;
    return First + Triangle * 3;
}

// How far what the draw of Slot shows may lie from the full mesh, in centimeters
public float GetStray(uint Slot)
{
    FClusterWork* Work = Draw.Clusters;
    return Work != nullptr && Slot >= Work.FirstVisible ? Work.Places[Slot - Work.FirstVisible].Stray : 0.0;
}

// The mip level that anisotropic filtering reads of Texture where its coordinate changes by these per pixel
float GetMipLevel(uint Texture, float2 AcrossX, float2 AcrossY)
{
    uint Width;
    uint Height;
    uint Levels;
    WrappedTextures[NonUniformResourceIndex(Texture)].GetDimensions(0, Width, Height, Levels);
    const float2 Size = float2(Width, Height);
    const float First = length(AcrossX * Size);
    const float Second = length(AcrossY * Size);

    // Samples side by side along the longer way cover up to so many times the shorter one
    static const float MostAnisotropy = 16.0;
    const float Level = log2(max(max(min(First, Second), max(First, Second) / MostAnisotropy), 1e-9));
    return clamp(Level, 0.0, float(Levels - 1));
}
