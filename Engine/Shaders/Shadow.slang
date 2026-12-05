// Shadow maps: the depth of each shadow caster as the sun sees it, into one cascade of the map.
// Depth is reversed: 1 nearest the sun

struct FInstance
{
    float4 World[4];
    float3 Tint;
    float EmissiveScale;
    float4 Sphere;
    uint Material;
    uint Cell;

    // 1 when it casts shadows
    uint Flags;

    uint Batch;
};

struct FShadowConstants
{
    // Eye-relative world space to the cascade's clip space, by column
    float4 ViewProjection[4];

    FInstance* Instances;

    // The instances each draw shows, after culling
    uint* Visible;
};

[[vk::push_constant]]
ConstantBuffer<FShadowConstants> Constants;

// Point moved by the matrix given by its columns
float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}

[shader("vertex")]
float4 VertexMain(float3 Position : POSITION, uint Slot : SV_VulkanInstanceID) : SV_Position
{
    const FInstance Instance = Constants.Instances[Constants.Visible[Slot]];
    const float4 World = Transform(Instance.World, float4(Position, 1.0));
    float4 Clip = Transform(Constants.ViewProjection, World);

    // Casters between the sun and the cascade's box are flattened onto its sun side, so they still cast
    Clip.z = min(Clip.z, Clip.w);
    return Clip;
}
