// The outline's mask: outlined meshes in a small image, marking cover and visibility

import Common;
import Instance;
import Wind;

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

    // The wind; null when nothing sways
    FWind* Wind;

    // The scene's depth image, as large as the mask
    uint DepthTexture;

    // 1 for a view without perspective
    uint Orthographic;

    // How far the depth image is drawn aside, as a share of the picture
    float2 Shift;
};

[[vk::push_constant]]
ConstantBuffer<FOutlineMaskConstants> Constants;

// Each draw is one section, its number given as the first instance
[shader("vertex")]
float4 VertexMain(float3 Position : POSITION, uint Index : SV_VulkanInstanceID) : SV_Position
{
    const FSection Section = Constants.Sections[Index];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const float3 World = SwayPlace(Constants.Wind, Primitive, Section.Primitive, Section.Material, Constants.Eye,
                                   PlacePoint(Primitive, Constants.Eye, Position));
    return Transform(Constants.ViewProjection, float4(World, 1.0));
}

// Covered, and seen where the mesh is at least as near as the scene
[shader("fragment")]
float4 FragmentMain(float4 Position : SV_Position) : SV_Target
{
    const float Depth = Position.z;
    const float Slack = Constants.Orthographic != 0 ? 1e-5 : Depth * 4e-3;
    float2 Size;
    Textures[NonUniformResourceIndex(Constants.DepthTexture)].GetDimensions(Size.x, Size.y);
    const float2 Place = Position.xy / Size + Constants.Shift;
    const float Seen = SceneShows(Constants.DepthTexture, Place, Depth, Slack);
    return Constants.Group == 0 ? float4(1.0, Seen, 0.0, 0.0) : float4(0.0, 0.0, 1.0, Seen);
}
