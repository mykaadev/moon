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

    // 1 when it casts shadows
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

    float Metallic;
    float Roughness;

    // How strongly the normal image tilts the surface, and how much of the occlusion image applies
    float NormalScale;
    float OcclusionStrength;

    // The images' indices among all textures; 0 for none
    uint BaseColorTexture;
    uint NormalTexture;
    uint MetalRoughTexture;
    uint OcclusionTexture;
    uint EmissiveTexture;

    // How many cells across and down the images are split into
    uint CellColumns;
    uint CellRows;

    // 1 when both sides are drawn
    uint Flags;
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

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    const FInstance Instance = Draw.Instances[Input.Instance];
    const FMaterial Material = Draw.Materials[Instance.Material];
    const float4 Sampled = WrappedTextures[NonUniformResourceIndex(Material.BaseColorTexture)].Sample(Input.TextureCoordinate);
    // Color images are sRGB textures, so the sample is already linear
    const float3 BaseColor = Sampled.rgb * Material.BaseColor.rgb * Instance.Tint;

    // Both sides are drawn: on a back face the normal turns around
    const float3 Normal = normalize(Input.Normal);
    FSurface Surface;
    Surface.Position = Input.WorldPosition;
    Surface.Normal = bFrontFace ? Normal : -Normal;
    Surface.BaseColor = BaseColor;
    Surface.Metallic = Material.Metallic;
    Surface.Roughness = Material.Roughness;
    Surface.Occlusion = 1.0;
    Surface.Emissive = Material.Emissive * Instance.EmissiveScale;
    return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}
