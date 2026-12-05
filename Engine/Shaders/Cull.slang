// Culling: for each view, each placed mesh whose bounding sphere is inside the view is added to
// that view's list of its draw, and that draw's instance count goes up by one. The first view
// is the camera's; the others are the sun's shadow cascades, which see only shadow casters

struct FInstance
{
    float4 World[4];
    float4 BaseColor;

    float3 Emissive;

    // Bit 0 when it casts shadows, bit 1 when it moved this step
    uint Flags;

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

// What one view sees
struct FCullView
{
    // Its planes, pointing in: a point is inside when dot(Plane.xyz, Point) + Plane.w >= 0
    float4 Planes[6];

    // 1 when only shadow casters count
    uint ShadowsOnly;

    // Casters with a smaller bounding radius cover less than a texel and are skipped
    float MinRadius;
    uint Unused0;
    uint Unused1;
};

struct FCullConstants
{
    FInstance* Instances;
    FDrawCommand* Commands;
    uint* Visible;
    FCullView* Views;

    // How many instances there are, and how many draws each view has
    uint Count;
    uint BatchCount;
    // Where the instances the camera sees are counted
    uint* CameraVisible;
};

[[vk::push_constant]]
ConstantBuffer<FCullConstants> Constants;

[shader("compute")]
[numthreads(64, 1, 1)]
void CullMain(uint3 Thread : SV_DispatchThreadID)
{
    const uint Index = Thread.x;
    if (Index >= Constants.Count)
    {
        return;
    }
    const FCullView View = Constants.Views[Thread.y];
    const FInstance Instance = Constants.Instances[Index];
    const float4 Sphere = Instance.Sphere;
    if (View.ShadowsOnly != 0 && ((Instance.Flags & 1) == 0 || Sphere.w < View.MinRadius))
    {
        return;
    }
    for (uint Plane = 0; Plane < 6; ++Plane)
    {
        if (dot(View.Planes[Plane].xyz, Sphere.xyz) + View.Planes[Plane].w < -Sphere.w)
        {
            return;
        }
    }
    const uint Command = Thread.y * Constants.BatchCount + Instance.Batch;
    uint Slot;
    InterlockedAdd(Constants.Commands[Command].InstanceCount, 1u, Slot);
    Constants.Visible[Constants.Commands[Command].FirstInstance + Slot] = Index;
    if (Thread.y == 0)
    {
        InterlockedAdd(*Constants.CameraVisible, 1u);
    }
}
