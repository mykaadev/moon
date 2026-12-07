// Culling: for each view, each section of a placed mesh whose bounding sphere is inside the view
// is added to that view's list of its draw, and that draw's instance count goes up by one. The
// first view is the camera's; the others are the sun's shadow cascades, which see only shadow
// casters. Draws that share a mesh page are issued as one run, cut short after its last draw that
// has an instance, so a view that sees nothing issues no draws.
// A mesh with levels of detail has sections for every level, and each view keeps only the simplest
// level whose error it allows.
// With occlusion culling the camera is culled twice: the first pass keeps what it saw last frame,
// which is drawn and gives the depth pyramid; the second tests everything inside the view against
// that pyramid, keeps what is seen and was not drawn yet, and writes what it saw for next frame

import Common;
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

    // How far a simpler level of detail may stray, in centimeters: LodBase plus LodPerDistance for
    // each centimeter away from the eye
    float LodBase;
    float LodPerDistance;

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

    // The sections inside the camera's view, not drawn by the first pass, that the depth pyramid hides
    uint Occluded;
};

// What the second pass of occlusion culling tests against
struct FOcclusion
{
    // Eye-relative world space to the camera's clip space when the pyramid was drawn, by column
    float4 ViewProjection[4];

    // The eye the pyramid was drawn from, relative to the world's origin
    float3 Eye;

    // How many levels the pyramid has
    uint LevelCount;

    // The size of the view, in pixels
    uint2 Size;

    // The view the second pass writes its draws into
    uint SecondView;
    uint Unused;

    // Where each level starts in Pyramid, by level, four to an element
    uint4 LevelStarts[4];

    // The pyramid: level n holds, for each block of 2^(n+1) pixels across and down, the farthest depth in it
    float* Pyramid;

    // By primitive: 1 when the camera saw it last frame, and where this frame's answers go
    uint* LastSeen;
    uint* Seen;
};

// One batch as culling reads it: its draw and the errors its level of detail is chosen between
struct FBatchDraw
{
    // Its draw, counted within a view
    uint Draw;

    // How far its level strays from the full mesh at most, and how far the next simpler level does,
    // in centimeters of the mesh's own space: a view picks it when the error it allows is at least
    // the first and below the second
    float LodError;
    float NextLodError;
    uint Unused;
};

struct FCullConstants
{
    FPrimitive* Primitives;
    FSection* Sections;
    FDrawCommand* Commands;
    uint* Visible;
    FCullView* Views;

    // By batch: its draw and its level's errors
    FBatchDraw* Draws;

    // Where culling counts what it lets through; null for no count
    FCullCounts* Counts;

    // How many section records there are, free ones too, and how many draws each view has
    uint Count;
    uint BatchCount;

    // The eye, relative to the world's origin
    float3 Eye;

    // 0 to cull every view once; 1 for occlusion culling's first pass, 2 for its second, which culls only the camera
    uint Pass;

    // What occlusion culling reads and writes; null without it
    FOcclusion* Occlusion;
};

[[vk::push_constant]]
ConstantBuffer<FCullConstants> Constants;

// The farthest depth in level Level of the pyramid at Texel
float PyramidDepth(FOcclusion* Occlusion, uint Level, uint2 Texel)
{
    const uint Width = (Occlusion.Size.x + (2u << Level) - 1) >> (Level + 1);
    return Occlusion.Pyramid[Occlusion.LevelStarts[Level / 4][Level % 4] + Texel.y * Width + Texel.x];
}

// True when the box around Sphere, relative to the eye, lies behind what the pyramid holds. Depth
// is reversed, so the box is hidden when its nearest depth is below the farthest depth of every
// pyramid texel under it. A box that reaches past the near plane is never hidden
bool IsOccluded(FOcclusion* Occlusion, float4 Sphere)
{
    const float3 Center = Sphere.xyz + Constants.Eye - Occlusion.Eye;
    float2 Low = float2(1.0e30, 1.0e30);
    float2 High = float2(-1.0e30, -1.0e30);
    float Nearest = 0.0;
    for (uint Corner = 0; Corner < 8; ++Corner)
    {
        const float3 Side = float3((Corner & 1) != 0 ? 1.0 : -1.0,
                                   (Corner & 2) != 0 ? 1.0 : -1.0,
                                   (Corner & 4) != 0 ? 1.0 : -1.0);
        const float4 Clip = Transform(Occlusion.ViewProjection, float4(Center + Side * Sphere.w, 1.0));
        if (Clip.w <= 0.0 || Clip.z >= Clip.w)
        {
            return false;
        }
        const float3 Device = Clip.xyz / Clip.w;
        Low = min(Low, Device.xy);
        High = max(High, Device.xy);
        Nearest = max(Nearest, Device.z);
    }

    // The pixels it covers, then the smallest level where they span two texels or fewer each way
    const float2 Size = float2(Occlusion.Size);
    const uint2 First = uint2(clamp((Low * 0.5 + 0.5) * Size, float2(0.0, 0.0), Size - 1.0));
    const uint2 Last = uint2(clamp((High * 0.5 + 0.5) * Size, float2(0.0, 0.0), Size - 1.0));
    uint Level = 0;
    while (Level + 1 < Occlusion.LevelCount && any(((Last >> (Level + 1)) - (First >> (Level + 1))) > 1u))
    {
        ++Level;
    }
    const uint2 Low2 = First >> (Level + 1);
    const uint2 High2 = Last >> (Level + 1);
    const float Farthest = min(min(PyramidDepth(Occlusion, Level, Low2),
                                   PyramidDepth(Occlusion, Level, uint2(High2.x, Low2.y))),
                               min(PyramidDepth(Occlusion, Level, uint2(Low2.x, High2.y)),
                                   PyramidDepth(Occlusion, Level, High2)));
    return Nearest < Farthest;
}

// True when Sphere, relative to the eye, lies at least partly inside every one of View's planes
bool IsInView(FCullView View, float4 Sphere)
{
    for (uint Plane = 0; Plane < View.PlaneCount; ++Plane)
    {
        if (dot(View.Planes[Plane].xyz, Sphere.xyz) + View.Planes[Plane].w < -Sphere.w)
        {
            return false;
        }
    }
    return true;
}

// True when Batch holds the level View shows of Primitive: the simplest level whose error, grown
// by the mesh's largest scale, the view allows at the sphere's nearest point
bool IsLevelShown(FCullView View, FPrimitive Primitive, FSection Section, FBatchDraw Batch, float4 Sphere)
{
    if (((Section.Lod >> 8) & 0xFFu) <= 1)
    {
        return true;
    }
    const float3 Axes = AxisLengths(Primitive);
    const float LargestScale = sqrt(max(Axes.x, max(Axes.y, Axes.z)));
    const float Distance = max(length(Sphere.xyz) - Sphere.w, 0.0);
    const float Allowed = (View.LodBase + View.LodPerDistance * Distance) / max(LargestScale, 1e-6);
    return !(Allowed < Batch.LodError || Allowed >= Batch.NextLodError);
}

// Occlusion culling's second pass: writes whether the camera sees Section's primitive and counts
// what the pyramid hides. True when the section is seen and the first pass did not draw it
bool IsNewlySeen(FOcclusion* Occlusion, FSection Section, float4 Sphere)
{
    const bool bOccluded = IsOccluded(Occlusion, Sphere);
    Occlusion.Seen[Section.Primitive] = bOccluded ? 0u : 1u;
    if (bOccluded)
    {
        // Counted only when the first pass did not draw it already
        if (Constants.Counts != nullptr)
        {
            const uint Hidden = WaveActiveCountBits(Occlusion.LastSeen[Section.Primitive] == 0);
            if (WaveIsFirstLane())
            {
                InterlockedAdd(Constants.Counts->Occluded, Hidden);
            }
        }
        return false;
    }
    return Occlusion.LastSeen[Section.Primitive] == 0;
}

// Adds section Index to draw Draw of view ViewIndex. The first instance of a draw makes its run
// issue at least up to it; true for that first instance
bool AddToDraw(uint ViewIndex, uint Draw, uint Index)
{
    const uint Command = ViewIndex * Constants.BatchCount + Draw;
    uint Slot;
    InterlockedAdd(Constants.Commands[Command].InstanceCount, 1u, Slot);
    Constants.Visible[Constants.Commands[Command].FirstInstance + Slot] = Index;
    if (Slot == 0)
    {
        const uint RunStart = Constants.Commands[Command].RunStart;
        InterlockedMax(Constants.Commands[ViewIndex * Constants.BatchCount + RunStart].DrawCount, Draw - RunStart + 1);
    }
    return Slot == 0;
}

// Counts what a view kept: one add for each wave of threads, not one for each instance; a group
// of threads is all in one view. bFirst is true for a draw's first instance
void CountKept(bool bCamera, uint Command, bool bFirst)
{
    if (Constants.Counts == nullptr)
    {
        return;
    }
    const uint Kept = WaveActiveCountBits(true);
    const uint Triangles = WaveActiveSum(Constants.Commands[Command].IndexCount / 3);
    const uint Draws = WaveActiveCountBits(bFirst);
    if (!WaveIsFirstLane())
    {
        return;
    }
    if (bCamera)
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
    FOcclusion* Occlusion = Constants.Occlusion;
    if (!IsInView(View, Sphere))
    {
        // Outside the camera's view it is not seen. Every section of a primitive answers the same
        if (Constants.Pass == 2)
        {
            Occlusion.Seen[Section.Primitive] = 0;
        }
        return;
    }
    const FBatchDraw Batch = Constants.Draws[Section.Batch];
    if (!IsLevelShown(View, Primitive, Section, Batch, Sphere))
    {
        return;
    }

    // The first pass draws for the camera only what it saw last frame; the second tests the rest
    // against the depth that drew
    uint ViewIndex = Thread.y;
    if (Constants.Pass == 1 && Thread.y == 0 && Occlusion.LastSeen[Section.Primitive] == 0)
    {
        return;
    }
    if (Constants.Pass == 2)
    {
        if (!IsNewlySeen(Occlusion, Section, Sphere))
        {
            return;
        }
        ViewIndex = Occlusion.SecondView;
    }
    const bool bFirst = AddToDraw(ViewIndex, Batch.Draw, Index);
    CountKept(Thread.y == 0, ViewIndex * Constants.BatchCount + Batch.Draw, bFirst);
}
