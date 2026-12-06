// Culling: for each view, each placed mesh whose bounding sphere is inside the view is added to
// that view's list of its draw, and that draw's instance count goes up by one. The first view
// is the camera's; the others are the sun's shadow cascades, which see only shadow casters.
// A mesh with levels of detail has instances for every level, and each view keeps only the
// level its size on screen picks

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

    // How much of the view's height a sphere of radius 1 spans, which picks the level of detail; with perspective, at a distance of 1
    float LodScale;

    // 1 when a sphere's size on screen shrinks with its distance from the eye
    uint LodPerspective;
};

// What culling counts
struct FCullCounts
{
    // The instances the camera sees
    uint VisibleInstances;

    // The triangles of what the camera sees, and of what the shadow cascades see
    uint Triangles;
    uint ShadowTriangles;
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
    // Where culling counts what it lets through; null for no count
    FCullCounts* Counts;
};

[[vk::push_constant]]
ConstantBuffer<FCullConstants> Constants;

// The level of detail for a mesh spanning ScreenSize of the view's height: level 1 below 0.25,
// each next level below half the last. The engine picks levels with the same steps
uint ChooseLod(float ScreenSize, uint LodCount)
{
    float Threshold = 0.25;
    uint Lod = 0;
    while (Lod + 1 < LodCount && ScreenSize < Threshold)
    {
        ++Lod;
        Threshold *= 0.5;
    }
    return Lod;
}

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
    const uint LodCount = (Instance.Lod >> 8) & 0xFFu;
    if (LodCount > 1)
    {
        const float Distance = View.LodPerspective != 0 ? max(length(Sphere.xyz), 1.0) : 1.0;
        if (ChooseLod(Sphere.w * View.LodScale / Distance, LodCount) != (Instance.Lod & 0xFFu))
        {
            return;
        }
    }
    const uint Command = Thread.y * Constants.BatchCount + Instance.Batch;
    uint Slot;
    InterlockedAdd(Constants.Commands[Command].InstanceCount, 1u, Slot);
    Constants.Visible[Constants.Commands[Command].FirstInstance + Slot] = Index;
    // One add for each wave of threads, not one for each instance; a group of threads is all in one view
    if (Constants.Counts != nullptr)
    {
        const uint Kept = WaveActiveCountBits(true);
        const uint Triangles = WaveActiveSum(Constants.Commands[Command].IndexCount / 3);
        if (WaveIsFirstLane())
        {
            if (Thread.y == 0)
            {
                InterlockedAdd(Constants.Counts->VisibleInstances, Kept);
                InterlockedAdd(Constants.Counts->Triangles, Triangles);
            }
            else
            {
                InterlockedAdd(Constants.Counts->ShadowTriangles, Triangles);
            }
        }
    }
}
