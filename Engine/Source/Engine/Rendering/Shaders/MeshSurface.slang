// The surface of a mesh at one pixel, however the pixel was found: its material, its light, how far it moved, and
// what the view modes show of it
module MeshSurface;

import Common;
import Culling;
import DebugViews;
import GridPattern;
import Instance;
import LightGrid;
import Lighting;
import ShadowPages;

// Where one batch's triangles are in GPU memory
public struct FMeshSource
{
    // Its page's indices, each counted from the mesh's first vertex
    public uint* Indices;

    // From the mesh's first vertex on: three numbers for each position, and AttributeSize for the rest
    public float* Positions;
    public float* Attributes;

    // Its first index in the page
    public uint FirstIndex;

    // 1 when its material shows both sides of each triangle
    public uint TwoSided;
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
float4 SampleImage(uint Texture, float2 Coordinate, float2 AcrossX, float2 AcrossY)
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
    const float3 Along = Input.Tangent.xyz - Normal * dot(Normal, Input.Tangent.xyz);
    if (dot(Along, Along) < 1e-12)
    {
        // A mesh without tangents finds them from the texture coordinate
        return TiltedNormal(Normal, PositionAcrossX, PositionAcrossY, AcrossX, AcrossY, Tilt * Material.NormalScale);
    }
    const float3 Tangent = normalize(Along);
    const float3 Bitangent = ((Input.Tangent.w < 0.0) != bMirrored ? -1.0 : 1.0) * cross(Normal, Tangent);
    const float Up = sqrt(saturate(1.0 - dot(Tilt, Tilt)));
    const float2 Scaled = Tilt * Material.NormalScale;
    return normalize(Tangent * Scaled.x + Bitangent * Scaled.y + Normal * Up);
}

// The normal tilted by Tilt along a frame from the texture coordinate
float3 TiltedNormal(float3 Normal, float3 PositionAcrossX, float3 PositionAcrossY, float2 AcrossX,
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

// Blends the layers after Material's slot into Surface; gives the blended normal tilt
float2 BlendLayers(inout FSurface Surface, FMaterial Material, uint Slot, float2 Coordinate,
                   float2 AcrossX, float2 AcrossY)
{
    const uint Count = min(Material.LayerCount, 4u);
    float4 Weights = SampleImage(Material.LayerWeightsTexture, Coordinate, AcrossX, AcrossY);
    Weights.x += 1e-4;
    const float Total = Weights.x + (Count > 1 ? Weights.y : 0.0) + (Count > 2 ? Weights.z : 0.0)
                        + (Count > 3 ? Weights.w : 0.0);
    float3 Color = 0.0;
    float Roughness = 0.0;
    float Metallic = 0.0;
    float Occlusion = 0.0;
    float2 Tilt = 0.0;
    for (uint Index = 0; Index < Count; ++Index)
    {
        const FMaterial Layer = Draw.Materials[Slot + 1 + Index];
        const float Weight = Weights[Index] / Total;
        const float2 LayerCoordinate = Coordinate * Layer.Tiling;
        const float2 LayerAcrossX = AcrossX * Layer.Tiling;
        const float2 LayerAcrossY = AcrossY * Layer.Tiling;
        const float3 Sampled = SampleImage(Layer.BaseColorTexture, LayerCoordinate, LayerAcrossX, LayerAcrossY).rgb;
        Color += Weight * Sampled * Layer.BaseColor.rgb;

        // Occlusion in red, roughness in green, metalness in blue
        const float3 Packed = SampleImage(Layer.MetalRoughTexture, LayerCoordinate, LayerAcrossX, LayerAcrossY).rgb;
        Roughness += Weight * Layer.Roughness * Packed.g;
        Metallic += Weight * Layer.Metallic * Packed.b;
        Occlusion += Weight * (1.0 + Layer.OcclusionStrength * (Packed.r - 1.0));
        if (Layer.NormalTexture != 0)
        {
            const float2 Stored = SampleImage(Layer.NormalTexture, LayerCoordinate, LayerAcrossX, LayerAcrossY).rg;
            Tilt += Weight * Layer.NormalScale * (Stored * 2.0 - 1.0);
        }
    }
    Surface.BaseColor *= Color;
    Surface.Roughness *= Roughness;
    Surface.Metallic *= Metallic;
    Surface.Occlusion *= Occlusion;
    return Tilt;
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
        const float2 Tilt = BlendLayers(Surface, Material, Section.Material, Coordinate, AcrossX, AcrossY);
        if (any(Tilt != 0.0))
        {
            Normal = TiltedNormal(Normal, PositionAcrossX, PositionAcrossY, AcrossX, AcrossY, Tilt);
        }
    }

    // A back face, seen only on a two-sided material, turns its normal around
    Surface.Normal = bFrontFace ? Normal : -Normal;
    Surface.VertexNormal = bFrontFace ? VertexNormal : -VertexNormal;
    return Surface;
}

// Surface lit, as exposed scene light
public float4 Lit(FSurface Surface)
{
    return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}

// What the smoothing of edges needs to know of how Input's pixel moved: only a mesh sent this frame moved by itself
public float2 GetOwnVelocity(FSurfacePoint Input)
{
    const bool bSent = Draw.Primitives[Draw.Sections[Input.Section].Primitive].UploadFrame == Draw.Frame;
    return bSent ? GetVelocity(Input) : float2(OnlyViewMoved);
}

// How far what Input's pixel shows moved on the picture since last frame, in pixels
float2 GetVelocity(FSurfacePoint Input)
{
    const uint Index = Draw.Sections[Input.Section].Primitive;
    const FPrimitive Primitive = Draw.Primitives[Index];
    FSceneConstants* Scene = Draw.Scene;
    float3 Before = Input.WorldPosition + Scene.EyeMoved;
    if (Primitive.UploadFrame == Draw.Frame)
    {
        // A record that another mesh had before says nothing of this one
        const FPrimitive Last = Draw.LastPrimitives[Index];
        if (Last.Id == Primitive.Id)
        {
            Before = MovePoint(Primitive, Last, Draw.Eye, Input.WorldPosition) + Scene.EyeMoved;
        }
    }
    const float4 Clip = Transform(Scene.LastViewProjection, float4(Before, 1.0));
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

// Sets which level of detail Pixel shows, and how many pixels that level strays from the full mesh
void FindDetail(FSection Section, FPrimitive Primitive, uint Shown, inout FDebugPixel Pixel)
{
    const FBatchDraw Batch = Draw.Batches[Section.Batch];
    const float3 Axes = AxisLengths(Primitive);
    const float Scale = sqrt(max(Axes.x, max(Axes.y, Axes.z)));
    float Error = Batch.LodError * Scale;
    float Distance = length(Primitive.Sphere.xyz - Draw.Eye) - Primitive.Sphere.w;
    Pixel.Lod = Section.Lod & 0xFFu;
    if (Shown != NoCluster)
    {
        // A cluster of the full mesh has no group and strays by nothing
        const uint Group = Batch.Clusters[Shown & ((1u << ClusterReasonShift) - 1)].Group;
        Pixel.Lod = 0;
        Error = 0.0;
        if (Group != NoGroup)
        {
            const FClusterGroup Finer = Batch.Groups[Group];
            Pixel.Lod = Finer.Level;
            Error = Finer.Error * Scale;
            Distance = length(PlacePoint(Primitive, Draw.Eye, Finer.Center)) - Finer.Radius * Scale;
        }
    }
    Pixel.LodError = 0.0;
    if (Draw.Clusters != nullptr && Error > 0.0)
    {
        Pixel.LodError =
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
    Pixel.Shade = 0.35 + 0.65 * saturate(dot(Surface.Normal, normalize(Draw.Scene.Eye - Input.WorldPosition)));
    Pixel.Draw = Section.Batch;
    Pixel.Instance = Instance.Id;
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
    FSurface Surface = EvaluateSurface(Input, Change, bFrontFace, bMasked);
    const uint Mode = Draw.Scene.ViewMode;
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
        bCluster ? Work.Draws[Slot - Work.FirstVisible].FirstIndex : Draw.Sources[Section.Batch].FirstIndex;
    return First + Triangle * 3;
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
