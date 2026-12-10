// The outline's mask: the outlined meshes drawn into a small image of their own, each pixel
// marking which outline covers it and whether the scene shows it there or something nearer
// covers it. Red and green are the full outline's cover and seen; blue and alpha the faint one's.
// Drawn with the largest value kept, so overlapping meshes merge into one shape

import Common;
import Instance;

struct FOutlineMaskConstants
{
    // Eye-relative world space to clip space, by column
    float4 ViewProjection[4];

    // The eye, relative to the world's origin
    float3 Eye;

    // 0 for the full outline, 1 for the faint one
    uint Group;

    // The scene's primitives, each one's place and mesh
    FPrimitive* Primitives;

    // The scene's sections, each a run of one primitive's triangles
    FSection* Sections;

    // The mask's size in pixels, the same as the scene's depth image
    float2 Size;

    // The scene's depth image
    uint DepthTexture;

    // 1 for a view without perspective
    uint Orthographic;
};

[[vk::push_constant]]
ConstantBuffer<FOutlineMaskConstants> Constants;

// Each draw is one section, its number given as the first instance
[shader("vertex")]
float4 VertexMain(float3 Position : POSITION, uint Section : SV_VulkanInstanceID) : SV_Position
{
    const FPrimitive Primitive = Constants.Primitives[Constants.Sections[Section].Primitive];
    const float3 World = PlacePoint(Primitive, Constants.Eye, Position);
    return Transform(Constants.ViewProjection, float4(World, 1.0));
}

// Covered, and seen where the mesh is at least as near as the scene, with slack for a simpler level
// of detail drawn in the scene: a share of the depth with perspective, a little without
[shader("fragment")]
float4 FragmentMain(float4 Position : SV_Position) : SV_Target
{
    const float Depth = Position.z;
    const float Slack = Constants.Orthographic != 0 ? 1e-5 : Depth * 4e-3;
    const float2 Place = Position.xy / Constants.Size;
    const float Seen =
        DepthMaps[NonUniformResourceIndex(Constants.DepthTexture)].SampleCmpLevelZero(Place, Depth + Slack);
    return Constants.Group == 0 ? float4(1.0, Seen, 0.0, 0.0) : float4(0.0, 0.0, 1.0, Seen);
}
