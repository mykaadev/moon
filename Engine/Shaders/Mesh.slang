// Meshes drawn with their instances' transforms and materials, lit in physical units. The
// result is scene luminance in nits, scaled by the exposure the last frame measured so that it
// fits in half floats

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

// One placed mesh run: where it is, its material and what changes it
struct FInstance
{
    // Mesh to world space, by column, relative to the eye
    float4 World[4];

    // Multiplies the material's base color
    float3 Tint;

    // Multiplies the light the material gives off
    float EmissiveScale;

    // The sphere around it in the world: center and radius
    float4 Sphere;

    // Its material's slot in the material buffer
    uint Material;

    // Which cell of the material's numbered images it shows
    uint Cell;

    // 1 when it casts shadows, plus 2 when its transform mirrors it
    uint Flags;

    // Its draw among the scene's
    uint Batch;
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

    // Pads the material to 80 bytes
    uint Unused;
};

struct FMeshConstants
{
    FSceneConstants* Scene;
    FExposure* Exposure;
    FInstance* Instances;

    // The instances each draw shows, after culling
    uint* Visible;

    // Every mesh's materials, by slot
    FMaterial* Materials;
};

[[vk::push_constant]]
ConstantBuffer<FMeshConstants> Draw;

// Every loaded texture, by its index, repeated past its edges
[[vk::binding(1, 0)]]
Sampler2D WrappedTextures[];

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
    const FInstance Instance = Draw.Instances[Index];
    const float4 World = Transform(Instance.World, float4(Input.Position, 1.0));
    Output.Position = Transform(Draw.Scene.ViewProjection, World);
    Output.WorldPosition = World.xyz;

    // Under an uneven scale a normal must shrink along the axes the mesh grows along: dividing it by
    // each axis's squared length before the transform does that, guarded for a flattened axis.
    // Tangents lie along the surface and follow the transform as they are
    const float3 Lengths = float3(dot(Instance.World[0].xyz, Instance.World[0].xyz), dot(Instance.World[1].xyz, Instance.World[1].xyz), dot(Instance.World[2].xyz, Instance.World[2].xyz));
    Output.Normal = Transform(Instance.World, float4(Input.Normal / max(Lengths, 1e-8), 0.0)).xyz;
    Output.Tangent = float4(Transform(Instance.World, float4(Input.Tangent.xyz, 0.0)).xyz, Input.Tangent.w);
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

// The lit color of a mesh's pixel. With bMasked, pixels whose alpha falls below the material's
// cutoff are cut out; only the masked entry asks for that, so opaque meshes keep early depth tests
float4 ShadeMesh(FVertexOutput Input, bool bFrontFace, bool bMasked)
{
    const FInstance Instance = Draw.Instances[Input.Instance];
    const FMaterial Material = Draw.Materials[Instance.Material];
    const float2 Coordinate = CellCoordinate(Input.TextureCoordinate, Material, Instance.Cell);
    const float2 AcrossX = ddx(Coordinate);
    const float2 AcrossY = ddy(Coordinate);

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

    // A back face, seen only on a two-sided material, turns its normal around
    const float3 VertexNormal = normalize(Input.Normal);
    const float3 Normal = MappedNormal(Input, Material, (Instance.Flags & 2) != 0, Coordinate, AcrossX, AcrossY, VertexNormal);
    Surface.Normal = bFrontFace ? Normal : -Normal;
    Surface.VertexNormal = bFrontFace ? VertexNormal : -VertexNormal;
    return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return ShadeMesh(Input, bFrontFace, false);
}

[shader("fragment")]
float4 MaskedMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    return ShadeMesh(Input, bFrontFace, true);
}
