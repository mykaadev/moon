// Shadow maps: the depth of each shadow caster as the sun sees it, into one cascade of the map.
// Depth is reversed: 1 nearest the sun

import Instance;

struct FShadowConstants
{
    // Eye-relative world space to the cascade's clip space, by column
    float4 ViewProjection[4];

    // The eye, relative to the world's origin
    float3 Eye;
    uint Unused;

    FPrimitive* Primitives;
    FSection* Sections;

    // The sections each draw shows, after culling
    uint* Visible;
};

[[vk::push_constant]]
ConstantBuffer<FShadowConstants> Constants;


[shader("vertex")]
float4 VertexMain(float3 Position : POSITION, uint Slot : SV_VulkanInstanceID) : SV_Position
{
    const FSection Section = Constants.Sections[Constants.Visible[Slot]];
    const float3 World = PlacePoint(Constants.Primitives[Section.Primitive], Constants.Eye, Position);
    float4 Clip = Transform(Constants.ViewProjection, float4(World, 1.0));

    // Casters between the sun and the cascade's box are flattened onto its sun side, so they still cast
    Clip.z = min(Clip.z, Clip.w);
    return Clip;
}
