// Culling: for each view, each placed mesh whose bounding sphere is inside the view is added to
// that view's list of one of its draws, and that draw's instance count goes up by one. A run with
// simpler levels of detail has a draw for each, side by side; the view picks the simplest whose
// error it allows. The first view is the camera's; the others are the sun's shadow cascades,
// which see only shadow casters

import Instance;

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

    // How far a simpler level of detail may stray, in centimeters: LodBase plus LodPerDistance for each centimeter away from the eye
    float LodBase;
    float LodPerDistance;
};

// One draw's level of detail
struct FBatchLod
{
    // How far its surface strays from the full run's at most, in centimeters of the mesh's own space
    float Error;

    // For a run's full draw, how many levels of detail follow from it, itself included; 1 otherwise
    uint Count;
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
    // Where the instances and the triangles the camera sees are counted; null for no count
    uint* CameraVisible;

    // Each draw's level of detail
    FBatchLod* Lods;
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
    if (View.ShadowsOnly != 0 && ((Instance.Flags & InstanceCastsShadows) == 0 || Sphere.w < View.MinRadius))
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
    // The simplest level whose error, grown by the mesh's largest scale, the view allows at the sphere's nearest point
    uint Lod = 0;
    const uint LodCount = Constants.Lods[Instance.Batch].Count;
    if (LodCount > 1)
    {
        const float LargestScale = sqrt(max(dot(Instance.World[0].xyz, Instance.World[0].xyz), max(dot(Instance.World[1].xyz, Instance.World[1].xyz), dot(Instance.World[2].xyz, Instance.World[2].xyz))));
        const float Distance = max(length(Sphere.xyz) - Sphere.w, 0.0);
        const float Allowed = (View.LodBase + View.LodPerDistance * Distance) / max(LargestScale, 1e-6);
        while (Lod + 1 < LodCount && Constants.Lods[Instance.Batch + Lod + 1].Error <= Allowed)
        {
            ++Lod;
        }
    }
    const uint Command = Thread.y * Constants.BatchCount + Instance.Batch + Lod;
    uint Slot;
    InterlockedAdd(Constants.Commands[Command].InstanceCount, 1u, Slot);
    Constants.Visible[Constants.Commands[Command].FirstInstance + Slot] = Index | (Lod << VisibleLodShift);
    // One add for each wave of threads, not one for each instance
    if (Thread.y == 0 && Constants.CameraVisible != nullptr)
    {
        const uint Kept = WaveActiveCountBits(true);
        const uint Triangles = WaveActiveSum(Constants.Commands[Command].IndexCount / 3);
        if (WaveIsFirstLane())
        {
            InterlockedAdd(Constants.CameraVisible[0], Kept);
            InterlockedAdd(Constants.CameraVisible[1], Triangles);
        }
    }
}
