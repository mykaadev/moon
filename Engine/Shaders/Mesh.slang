// Meshes drawn with their instances' transforms and materials, lit in physical units. The
// result is scene luminance in nits, scaled by the exposure the last frame measured so that it
// fits in half floats. A debug fragment entry draws the view modes instead

import DebugViews;
import Instance;
import Lighting;

struct FExposure
{
    // The exposure value it was set from
    float Ev100;

    // Scene luminance in nits times this is what the tonemapper reads
    float Exposure;

    // The new exposure over the one the scene was drawn with
    float Scale;

    // 1 once measured
    float Measured;
};

// How one run of a mesh's triangles looks
struct FMaterial
{
    // Linear base color and opacity
    float4 BaseColor;

    // Light the surface gives off itself, in nits
    float3 Emissive;

    // Points whose coverage is below this are cut out; 0 for a surface drawn whole
    float AlphaCutoff;

    // 0 for non-metals, 1 for metals
    float Metallic;

    // 0 for a mirror, 1 for chalk
    float Roughness;

    // How strongly the normal image tilts the surface
    float NormalScale;

    // How much of the occlusion image applies
    float OcclusionStrength;

    // The base color image's index among all textures; 0 for none
    uint BaseColorTexture;

    // The normal image's index among all textures; 0 for none
    uint NormalTexture;

    // The metal (blue) and roughness (green) image's index among all textures; 0 for none
    uint MetalRoughTexture;

    // The occlusion image's index among all textures; 0 for none
    uint OcclusionTexture;

    // The emissive image's index among all textures; 0 for none
    uint EmissiveTexture;

    // How many cells across the images are split into
    uint CellColumns;

    // How many cells down the images are split into
    uint CellRows;

    // For a layer, how many times its images repeat across the texture coordinates
    float Tiling;

    // How many layers follow in the next slots, each a material of its own whose images blend in; 0 for a plain material
    uint LayerCount;

    // The image whose red, green, blue and alpha weigh the layers in order; 0 for none, which weighs them equally
    uint LayerWeightsTexture;

    // Pads the material to 96 bytes
    uint2 Unused;
};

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
};

[[vk::push_constant]]
ConstantBuffer<FMeshConstants> Draw;

// Every loaded texture, by its index, repeated past its edges
[[vk::binding(1, 0)]]
Sampler2D WrappedTextures[];

// Middle gray, as a base color
static const float MiddleGray = 0.18;

struct FVertexInput
{
    float3 Position : POSITION;
    float3 Normal : NORMAL;
    float2 TextureCoordinate : TEXCOORD0;

    // The direction the texture's U grows along, and which way V runs; zero without tangents
    float4 Tangent : TANGENT;
};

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

    // Under an uneven scale a normal must shrink along the axes the mesh grows along: dividing it by
    // each axis's squared length before the transform does that, guarded for a flattened axis.
    // Tangents lie along the surface and follow the transform as they are
    Output.Normal = PlaceVector(Primitive, Input.Normal / max(AxisLengths(Primitive), 1e-8));
    Output.Tangent = float4(PlaceVector(Primitive, Input.Tangent.xyz), Input.Tangent.w);
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Instance = Index;
    return Output;
}

// The texture coordinate moved onto the instance's cell: the model's coordinates cover the first
// cell, at the image's top left, and cells count across, then down
float2 CellCoordinate(float2 Coordinate, FMaterial Material, uint Cell)
{
    const uint Column = Cell % Material.CellColumns;
    const uint Row = (Cell / Material.CellColumns) % Material.CellRows;
    return Coordinate + float2(Column, Row) / float2(Material.CellColumns, Material.CellRows);
}

// One of the material's images at Coordinate. The coordinate's change across the pixel is taken
// before any branch, so images read only for some materials still pick the right detail level
float4 SampleImage(uint Texture, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    return WrappedTextures[NonUniformResourceIndex(Texture)].SampleGrad(Coordinate, AcrossX, AcrossY);
}

// The normal tilted by the material's normal image, which stores the tilt in red and green only:
// the third part is rebuilt, so two-channel compressed images read the same. A mirrored instance
// turns the bitangent around, since mirroring turns the cross product of normal and tangent around
float3 MappedNormal(FVertexOutput Input, FMaterial Material, bool bMirrored, float2 Coordinate, float2 AcrossX, float2 AcrossY, float3 Normal)
{
    const float3 Along = Input.Tangent.xyz - Normal * dot(Normal, Input.Tangent.xyz);
    if (Material.NormalTexture == 0 || dot(Along, Along) < 1e-12)
    {
        return Normal;
    }
    const float3 Tangent = normalize(Along);
    const float3 Bitangent = ((Input.Tangent.w < 0.0) != bMirrored ? -1.0 : 1.0) * cross(Normal, Tangent);
    const float2 Tilt = SampleImage(Material.NormalTexture, Coordinate, AcrossX, AcrossY).rg * 2.0 - 1.0;
    const float Up = sqrt(saturate(1.0 - dot(Tilt, Tilt)));
    return normalize(Tangent * (Tilt.x * Material.NormalScale) + Bitangent * (Tilt.y * Material.NormalScale) + Normal * Up);
}

// The normal tilted by Tilt, a normal map's red and green, along a frame that follows the
// texture coordinate across the pixel: for meshes without tangents, such as made in code
float3 TiltedNormal(float3 Normal, float3 PositionAcrossX, float3 PositionAcrossY, float2 AcrossX, float2 AcrossY, float2 Tilt)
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

// Blends the layers that follow Material's slot into Surface: each layer's images repeat its
// tiling times across the coordinates, weighed by the layer weights image, and their color,
// roughness, metalness and occlusion multiply Surface's. Every layer is read, whatever its weight.
// Gives the blended normal tilt
float2 BlendLayers(inout FSurface Surface, FMaterial Material, uint Slot, float2 Coordinate, float2 AcrossX, float2 AcrossY)
{
    const uint Count = min(Material.LayerCount, 4u);
    float4 Weights = SampleImage(Material.LayerWeightsTexture, Coordinate, AcrossX, AcrossY);
    Weights.x += 1e-4;
    const float Total = Weights.x + (Count > 1 ? Weights.y : 0.0) + (Count > 2 ? Weights.z : 0.0) + (Count > 3 ? Weights.w : 0.0);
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
        Color += Weight * SampleImage(Layer.BaseColorTexture, LayerCoordinate, LayerAcrossX, LayerAcrossY).rgb * Layer.BaseColor.rgb;

        // Occlusion in red, roughness in green, metalness in blue
        const float3 Packed = SampleImage(Layer.MetalRoughTexture, LayerCoordinate, LayerAcrossX, LayerAcrossY).rgb;
        Roughness += Weight * Layer.Roughness * Packed.g;
        Metallic += Weight * Layer.Metallic * Packed.b;
        Occlusion += Weight * (1.0 + Layer.OcclusionStrength * (Packed.r - 1.0));
        if (Layer.NormalTexture != 0)
        {
            Tilt += Weight * Layer.NormalScale * (SampleImage(Layer.NormalTexture, LayerCoordinate, LayerAcrossX, LayerAcrossY).rg * 2.0 - 1.0);
        }
    }
    Surface.BaseColor *= Color;
    Surface.Roughness *= Roughness;
    Surface.Metallic *= Metallic;
    Surface.Occlusion *= Occlusion;
    return Tilt;
}

// The surface of Input's instance at Input's pixel. With bMasked, pixels whose alpha falls below
// the material's cutoff are cut out; the lit scene asks for that only in the masked entry, so
// opaque meshes keep early depth tests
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
    if (bMasked && Sampled.a * Material.BaseColor.a < Material.AlphaCutoff)
    {
        discard;
    }
    FSurface Surface;
    Surface.Position = Input.WorldPosition;
    Surface.BaseColor = Sampled.rgb * Material.BaseColor.rgb * Instance.Tint;
    Surface.Metallic = Material.Metallic;
    Surface.Roughness = Material.Roughness;
    Surface.Occlusion = 1.0;
    Surface.Emissive = Material.Emissive * Instance.EmissiveScale;

    // Occlusion in red, roughness in green, metalness in blue, as one image or two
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

    // A layered material blends its layers in, their normal maps along the texture coordinates
    const float3 VertexNormal = normalize(Input.Normal);
    float3 Normal = MappedNormal(Input, Material, (Instance.Flags & InstanceMirrored) != 0, Coordinate, AcrossX, AcrossY, VertexNormal);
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

// The lit scene
[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return float4(ShadeSurface(EvaluateSurface(Input, bFrontFace, false), Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}

// The lit scene, for materials that cut out pixels
[shader("fragment")]
float4 MaskedMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return float4(ShadeSurface(EvaluateSurface(Input, bFrontFace, true), Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}

// Where Position, whose normal is Normal, lies in the sun's shadow: the cascade that shades it,
// or NoCascade, and whether its region of that cascade's map was drawn this frame
void FindCascade(float3 Position, float3 Normal, out uint Cascade, out uint Region)
{
    float4 Clip;
    float2 Local;
    float Edge;
    if (!SelectCascade(Draw.Scene, Position, Normal, Cascade, Clip, Local, Edge))
    {
        Cascade = NoCascade;
        Region = ShadowNone;
        return;
    }
    const FCascade Candidate = Draw.Scene.Cascades[Cascade];
    if (Candidate.Kept == 0)
    {
        Region = ShadowEveryFrame;
        return;
    }
    const uint2 Cell = min(uint2(Local * 8.0), uint2(7));
    const uint Bit = Cell.y * 8 + Cell.x;
    const uint Word = Bit < 32 ? Candidate.RedrawnRegions.x : Candidate.RedrawnRegions.y;
    Region = ((Word >> (Bit % 32)) & 1) != 0 ? ShadowRedrawn : ShadowKept;
}

// The view the scene's constants name, in place of the lit scene. Cut-out pixels stay cut out
[shader("fragment")]
float4 FragmentDebug(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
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
        return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
    }
    const FSection Section = Draw.Sections[Input.Instance];
    const FPrimitive Instance = Draw.Primitives[Section.Primitive];
    FDebugPixel Pixel;
    Pixel.BaseColor = Surface.BaseColor;
    Pixel.Shade = 0.35 + 0.65 * saturate(dot(Surface.Normal, normalize(Draw.Scene.Eye - Input.WorldPosition)));
    Pixel.Draw = Section.Batch;
    Pixel.Instance = Instance.Id;
    Pixel.bMoved = (Instance.Flags & InstanceMoved) != 0;
    Pixel.Lod = Section.Lod & 0xFFu;
    Pixel.bUploaded = Instance.UploadFrame == Draw.Frame;
    Pixel.bSecondPass = Draw.Pass == 2;
    Pixel.bMovingCaster = (Instance.Flags & (InstanceCastsShadows | InstanceMovingLately)) == (InstanceCastsShadows | InstanceMovingLately);

    // The mip level the sampler reads of the base color image, anisotropic filtering included
    Pixel.MipLevel = -1.0;
    const FMaterial Material = Draw.Materials[Section.Material];
    if (Mode == DebugMipLevels && Material.BaseColorTexture != 0)
    {
        const float2 Coordinate = CellCoordinate(Input.TextureCoordinate, Material, Instance.Cell);
        Pixel.MipLevel = WrappedTextures[NonUniformResourceIndex(Material.BaseColorTexture)].CalculateLevelOfDetail(Coordinate);
    }
    Pixel.Cascade = NoCascade;
    Pixel.Region = ShadowNone;
    if (Mode == DebugShadowCascades || Mode == DebugShadowRegions)
    {
        FindCascade(Input.WorldPosition, Surface.VertexNormal, Pixel.Cascade, Pixel.Region);
    }
    return float4(DebugColor(Mode, Pixel, Draw.Scene.Ramp), 1.0);
}
