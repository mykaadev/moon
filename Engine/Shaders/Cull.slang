// Culling: for each view, each section of a placed mesh whose bounding sphere is inside the view
// is added to that view's list of its draw, and that draw's instance count goes up by one. The
// first view is the camera's; the others are the sun's shadow cascades, which see only shadow
// casters. Draws that share a mesh page are issued as one run, cut short after its last draw that
// has an instance, so a view that sees nothing issues no draws.
// A mesh with levels of detail has sections for every level, and each view keeps only the level
// its size on screen picks

import Instance;

// One indirect indexed draw, as the GPU reads it, and the run of draws it is issued in
struct FDrawCommand
{
    uint IndexCount;
    uint InstanceCount;
    uint FirstIndex;
    int VertexOffset;
    uint FirstInstance;

    // The draw that starts its run, counted within its view
    uint RunStart;

    // On a run's first draw: how many of the run's draws the GPU issues, up to the last with an instance
    uint DrawCount;
    uint Unused;
};

// What one view sees
struct FCullView
{
    // Its planes, pointing in: a point is inside when dot(Plane.xyz, Point) + Plane.w >= 0
    float4 Planes[12];

    // Only primitives whose flags, masked by FlagMask, equal FlagMatch count
    uint FlagMask;

    // Casters with a smaller bounding radius cover less than a texel and are skipped
    float MinRadius;

    // How much of the view's height a sphere of radius 1 spans, which picks the level of detail; with perspective, at a distance of 1
    float LodScale;

    // 1 when a sphere's size on screen shrinks with its distance from the eye
    uint LodPerspective;

    // How many of Planes it tests
    uint PlaneCount;

    // The flags FlagMask must leave
    uint FlagMatch;
    uint Unused[2];
};

// What culling counts
struct FCullCounts
{
    // The instances the camera sees
    uint VisibleInstances;

    // The triangles of what the camera sees, and of what the shadow cascades see
    uint Triangles;
    uint ShadowTriangles;

    // The shadow cascades' draws that have an instance
    uint ShadowDraws;
};

struct FCullConstants
{
    FPrimitive* Primitives;
    FSection* Sections;
    FDrawCommand* Commands;
    uint* Visible;
    FCullView* Views;

    // By batch: its draw, counted within a view
    uint* Draws;

    // Where culling counts what it lets through; null for no count
    FCullCounts* Counts;

    // How many section records there are, free ones too, and how many draws each view has
    uint Count;
    uint BatchCount;

    // The eye, relative to the world's origin
    float3 Eye;
    uint Unused;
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
    const FSection Section = Constants.Sections[Index];
    if (Section.Primitive == FreeSection)
    {
        return;
    }
    const FCullView View = Constants.Views[Thread.y];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const float4 Sphere = float4(Primitive.Sphere.xyz - Constants.Eye, Primitive.Sphere.w);
    if ((Primitive.Flags & View.FlagMask) != View.FlagMatch || Sphere.w < View.MinRadius)
    {
        return;
    }
    for (uint Plane = 0; Plane < View.PlaneCount; ++Plane)
    {
        if (dot(View.Planes[Plane].xyz, Sphere.xyz) + View.Planes[Plane].w < -Sphere.w)
        {
            return;
        }
    }
    const uint LodCount = (Section.Lod >> 8) & 0xFFu;
    if (LodCount > 1)
    {
        const float Distance = View.LodPerspective != 0 ? max(length(Sphere.xyz), 1.0) : 1.0;
        if (ChooseLod(Sphere.w * View.LodScale / Distance, LodCount) != (Section.Lod & 0xFFu))
        {
            return;
        }
    }
    const uint Draw = Constants.Draws[Section.Batch];
    const uint Command = Thread.y * Constants.BatchCount + Draw;
    uint Slot;
    InterlockedAdd(Constants.Commands[Command].InstanceCount, 1u, Slot);
    Constants.Visible[Constants.Commands[Command].FirstInstance + Slot] = Index;

    // The first instance of a draw makes its run issue at least up to it
    const bool bFirst = Slot == 0;
    if (bFirst)
    {
        const uint RunStart = Constants.Commands[Command].RunStart;
        InterlockedMax(Constants.Commands[Thread.y * Constants.BatchCount + RunStart].DrawCount, Draw - RunStart + 1);
    }
    // One add for each wave of threads, not one for each instance; a group of threads is all in one view
    if (Constants.Counts != nullptr)
    {
        const uint Kept = WaveActiveCountBits(true);
        const uint Triangles = WaveActiveSum(Constants.Commands[Command].IndexCount / 3);
        const uint Draws = WaveActiveCountBits(bFirst);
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
                InterlockedAdd(Constants.Counts->ShadowDraws, Draws);
            }
        }
    }
}
