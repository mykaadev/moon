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

// One placed mesh run: where it is and how its surface looks
struct FInstance
{
    // Mesh to world space, by column, relative to the eye
    float4 World[4];

    // Linear base color and opacity
    float4 BaseColor;

    // Light the surface gives off itself, in nits
    float4 Emissive;

    // The sphere around it in the world: center and radius
    float4 Sphere;

    float Metallic;
    float Roughness;

    // The base color texture's index; 0 is plain white
    uint Texture;

    // Its draw among the scene's
    uint Batch;
};

struct FMeshConstants
{
    FSceneConstants* Scene;
    FExposure* Exposure;
    FInstance* Instances;

    // The instances each draw shows, after culling
    uint* Visible;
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
    const float4 Sampled = WrappedTextures[NonUniformResourceIndex(Instance.Texture)].Sample(Input.TextureCoordinate);
    // Color images are sRGB textures, so the sample is already linear
    const float3 BaseColor = Sampled.rgb * Instance.BaseColor.rgb;

    // Both sides are drawn: on a back face the normal turns around
    const float3 Normal = normalize(Input.Normal);
    FSurface Surface;
    Surface.Position = Input.WorldPosition;
    Surface.Normal = bFrontFace ? Normal : -Normal;
    Surface.BaseColor = BaseColor;
    Surface.Metallic = Instance.Metallic;
    Surface.Roughness = Instance.Roughness;
    Surface.Occlusion = 1.0;
    Surface.Emissive = Instance.Emissive.rgb;
    return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
}
