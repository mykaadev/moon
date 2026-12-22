// Meshes drawn with instance transforms and materials, lit in physical units

import Common;
import Culling;
import DebugViews;
import GridPattern;
import Instance;
import LightGrid;
import Lighting;
import ShadowPages;

struct FMeshConstants
{
    FSceneConstants* Scene;
    FExposure* Exposure;
    FPrimitive* Primitives;
    FSection* Sections;

    // The sections each draw shows, after culling
    uint* Visible;

    // Every mesh's materials, by slot
    FMaterial* Materials;

    // The eye, relative to the world's origin, and the frame's number
    float3 Eye;
    uint Frame;

    // 2 while drawing what occlusion culling's second pass found, else 0 or 1
    uint Pass;
    uint Unused;

    // By batch: the draw of its sections
    FBatchDraw* Batches;

    // The clusters drawn, which the debug views read; null when no mesh is drawn in clusters
    FClusterWork* Clusters;

    // The primitives sent this frame as they were before it, by number; the others are old
    FPrimitive* LastPrimitives;
};

[[vk::push_constant]]
ConstantBuffer<FMeshConstants> Draw;

// The velocity of a pixel that last frame could not see
static const float NeverSeen = 30000.0;

struct FVertexOutput
{
    float4 Position : SV_Position;
    float3 WorldPosition : POSITION;
    float3 Normal : NORMAL;
    float2 TextureCoordinate : TEXCOORD0;
    float4 Tangent : TANGENT;
    nointerpolation uint Instance : INSTANCE;
};

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    FVertexOutput Output;
    const uint Index = Draw.Visible[Slot];
    const FPrimitive Primitive = Draw.Primitives[Draw.Sections[Index].Primitive];
    const float3 World = PlacePoint(Primitive, Draw.Eye, Input.Position);
    Output.Position = Transform(Draw.Scene.ViewProjection, float4(World, 1.0));
    Output.WorldPosition = World;

    // Tangents lie along the surface and follow the transform as they are
    Output.Normal = PlaceNormal(Primitive, Input.Normal);
    Output.Tangent = float4(PlaceVector(Primitive, Input.Tangent.xyz), Input.Tangent.w);
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Instance = Index;
    return Output;
}

// What the debug views read of a vertex
struct FDebugVertex
{
    FVertexOutput Vertex;

    // Its cluster among its section's, with why the camera culled it in the high bits; or NoCluster
    nointerpolation uint Shown : SHOWN;
};

[shader("vertex")]
FDebugVertex DebugVertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    FDebugVertex Output;
    Output.Vertex = VertexMain(Input, Slot);
    Output.Shown = NoCluster;

    // The clusters' places follow those of meshes drawn whole
    FClusterWork* Work = Draw.Clusters;
    if (Work != nullptr && Work.Shown != nullptr && Slot >= Work.FirstVisible)
    {
        Output.Shown = Work.Shown[Slot - Work.FirstVisible];
    }
    return Output;
}

// One of the material's images at Coordinate, with the pixel change taken before any branch
float4 SampleImage(uint Texture, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    return WrappedTextures[NonUniformResourceIndex(Texture)].SampleGrad(Coordinate, AcrossX, AcrossY);
}

// The normal tilted by the material's normal image, which stores red and green only
float3 MappedNormal(FVertexOutput Input, FMaterial Material, bool bMirrored, float2 Coordinate,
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
FSurface EvaluateSurface(FVertexOutput Input, bool bFrontFace, bool bMasked)
{
    const FSection Section = Draw.Sections[Input.Instance];
    const FPrimitive Instance = Draw.Primitives[Section.Primitive];
    const FMaterial Material = Draw.Materials[Section.Material];
    const float2 Coordinate = CellCoordinate(Input.TextureCoordinate, Material, Instance.Cell);
    const float2 AcrossX = ddx(Coordinate);
    const float2 AcrossY = ddy(Coordinate);
    const float3 PositionAcrossX = ddx(Input.WorldPosition);
    const float3 PositionAcrossY = ddy(Input.WorldPosition);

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
float4 Lit(FSurface Surface)
{
    return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}

// What the smoothing of edges needs to know of how Input's pixel moved: only a mesh sent this frame moved by itself
float2 GetOwnVelocity(FVertexOutput Input)
{
    const bool bSent = Draw.Primitives[Draw.Sections[Input.Instance].Primitive].UploadFrame == Draw.Frame;
    return bSent ? GetVelocity(Input) : float2(OnlyViewMoved);
}

// How far what Input's pixel shows moved on the picture since last frame, in pixels
float2 GetVelocity(FVertexOutput Input)
{
    const uint Index = Draw.Sections[Input.Instance].Primitive;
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
    return Input.Position.xy - Scene.Shift - (Clip.xy / Clip.w * 0.5 + 0.5) * Scene.PictureSize;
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
    Pixel.Light = Lit(EvaluateSurface(Input, bFrontFace, false));
    Pixel.Velocity = GetOwnVelocity(Input);
    return Pixel;
}

// The same for materials that cut out pixels
[shader("fragment")]
FMovingPixel MovingMaskedMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)
{
    FMovingPixel Pixel;
    Pixel.Light = Lit(EvaluateSurface(Input, bFrontFace, true));
    Pixel.Velocity = GetOwnVelocity(Input);
    return Pixel;
}

// The lit scene
[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return Lit(EvaluateSurface(Input, bFrontFace, false));
}

// The lit scene, for materials that cut out pixels
[shader("fragment")]
float4 MaskedMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return Lit(EvaluateSurface(Input, bFrontFace, true));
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

// The view the scene's constants name, in place of the lit scene. Cut-out pixels stay cut out
[shader("fragment")]
float4 FragmentDebug(FDebugVertex Debug, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    const FVertexOutput Input = Debug.Vertex;
    FSurface Surface = EvaluateSurface(Input, bFrontFace, true);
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
    return float4(DebugColor(Mode, MakeDebugPixel(Input, Debug.Shown, Surface, Mode), Draw.Scene.Ramp), 1.0);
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

// What the view Mode needs to know of Input's pixel, whose surface is Surface and whose cluster is Shown
FDebugPixel MakeDebugPixel(FVertexOutput Input, uint Shown, FSurface Surface, uint Mode)
{
    const FSection Section = Draw.Sections[Input.Instance];
    const FPrimitive Instance = Draw.Primitives[Section.Primitive];
    FDebugPixel Pixel;
    Pixel.BaseColor = Surface.BaseColor;
    Pixel.Shade = 0.35 + 0.65 * saturate(dot(Surface.Normal, normalize(Draw.Scene.Eye - Input.WorldPosition)));
    Pixel.Draw = Section.Batch;
    Pixel.Instance = Instance.Id;
    Pixel.bMoved = (Instance.Flags & InstanceMoved) != 0;
    Pixel.bUploaded = Instance.UploadFrame == Draw.Frame;
    Pixel.bSecondPass = Draw.Pass == 2;

    // The mip level the sampler reads of the base color image, anisotropic filtering included
    Pixel.MipLevel = -1.0;
    const FMaterial Material = Draw.Materials[Section.Material];
    if (Mode == DebugMipLevels && Material.BaseColorTexture != 0)
    {
        const float2 Coordinate = CellCoordinate(Input.TextureCoordinate, Material, Instance.Cell);
        Pixel.MipLevel = WrappedTextures[NonUniformResourceIndex(Material.BaseColorTexture)]
                             .CalculateLevelOfDetail(Coordinate);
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
