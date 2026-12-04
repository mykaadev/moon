// Culling: each placed mesh whose bounding sphere is inside the view is added to its draw's
// list, and its draw's instance count goes up by one

struct FInstance
{
    float4 World[4];
    float4 BaseColor;
    float4 Emissive;
    float4 Sphere;
    float Metallic;
    float Roughness;
    uint Texture;
    uint Batch;
};

// One indirect indexed draw, as the GPU reads it
struct FDrawCommand
{
    uint IndexCount;
    uint InstanceCount;
    uint FirstIndex;
    int VertexOffset;
    uint FirstInstance;
};

struct FCullConstants
{
    FInstance* Instances;
    FDrawCommand* Commands;
    uint* Visible;

    // The view's planes, pointing in: a point is inside when dot(Plane.xyz, Point) + Plane.w >= 0
    float4 Planes[6];

    // How many instances there are
    uint Count;
};

[[vk::push_constant]]
ConstantBuffer<FCullConstants> Constants;

[shader("compute")]
[numthreads(64, 1, 1)]
void CullMain(uint Index : SV_DispatchThreadID)
{
    if (Index >= Constants.Count)
    {
        return;
    }
    const float4 Sphere = Constants.Instances[Index].Sphere;
    for (uint Plane = 0; Plane < 6; ++Plane)
    {
        if (dot(Constants.Planes[Plane].xyz, Sphere.xyz) + Constants.Planes[Plane].w < -Sphere.w)
        {
            return;
        }
    }
    const uint Batch = Constants.Instances[Index].Batch;
    uint Slot;
    InterlockedAdd(Constants.Commands[Batch].InstanceCount, 1u, Slot);
    Constants.Visible[Constants.Commands[Batch].FirstInstance + Slot] = Index;
}
