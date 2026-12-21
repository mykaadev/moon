// What the culling of whole meshes and of their clusters share
module Culling;

import Common;
import Instance;

// One indirect indexed draw, as the GPU reads it, and the run of draws it is issued in
public struct FDrawCommand
{
    public uint IndexCount;
    public uint InstanceCount;
    public uint FirstIndex;
    public int VertexOffset;
    public uint FirstInstance;

    // The draw that starts its run, counted within its view
    public uint RunStart;

    // On a run's first draw: how many of the run's draws the GPU issues
    public uint DrawCount;

    // Where the clusters of its run's meshes go, among the cluster bins
    public uint Bin;
};

// What one view sees
public struct FCullView
{
    // Its planes, pointing in: a point is inside when dot(Plane.xyz, Point) + Plane.w >= 0
    public float4 Planes[12];

    // Only primitives whose flags, masked by FlagMask, equal FlagMatch count
    public uint FlagMask;

    // Casters with a smaller bounding radius cover less than a texel and are skipped
    public float MinRadius;

    // How far a simpler level of detail may stray, in centimeters
    public float LodBase;
    public float LodPerDistance;

    // How many of Planes it tests
    public uint PlaneCount;

    // The flags FlagMask must leave
    public uint FlagMatch;
    public uint Unused[2];

    // With w 1 where it looks from, relative to the eye; with w 0 the direction it looks along
    public float4 Viewer;
};

// What culling counts
public struct FCullCounts
{
    // The instances the camera sees
    public uint VisibleInstances;

    // The triangles of what the camera sees, and of what the shadow cascades see
    public uint Triangles;
    public uint ShadowTriangles;

    // The shadow cascades' draws that have an instance
    public uint ShadowDraws;

    // The sections the first pass did not draw that the depth pyramid hides
    public uint Occluded;

    // The clusters the camera draws, and those the shadow cascades draw
    public uint Clusters;
    public uint ShadowClusters;

    // The camera's clusters that are outside of its view, that face away, and that the pyramid hides
    public uint ClustersOutside;
    public uint ClustersFacingAway;
    public uint ClustersHidden;

    // The sections drawn whole because the lists of clusters were full
    public uint ClustersFull;
};

// What the second pass of occlusion culling tests against
public struct FOcclusion
{
    // Eye-relative world space to the camera's clip space when the pyramid was drawn, by column
    public float4 ViewProjection[4];

    // The eye the pyramid was drawn from, relative to the world's origin
    public float3 Eye;

    // How many levels the pyramid has
    public uint LevelCount;

    // The size of the view, in pixels
    public uint2 Size;

    // The view the second pass writes its draws into
    public uint SecondView;
    public uint Unused;

    // Where each level starts in Pyramid, by level, four to an element
    public uint4 LevelStarts[4];

    // The pyramid: level n holds the farthest depth of each block of 2^(n+1) pixels
    public float* Pyramid;

    // By primitive: 1 if the camera saw it last frame, and this frame's answers
    public uint* LastSeen;
    public uint* Seen;
};

// Up to 64 clusters of one section for one view to test
public struct FClusterTask
{
    // The section, and its first cluster to test among its own
    public uint Section;
    public uint FirstCluster;

    // How many clusters; 0 for a task that did not fit
    public uint Count;

    // The view culling sees in the low 16 bits, and the view it draws into in the high ones
    public uint Views;
};

// The clusters that one run of draws of one view shows
public struct FClusterBin
{
    // Its first draw, and how many it has room for
    public uint First;
    public uint Capacity;

    // How many places its meshes asked for, and how many draws show its clusters
    public uint Reserved;
    public uint Count;
};

// The most groups that one side of a compute dispatch can have on every GPU; more go into the next row
public static const uint MostGroupsAcross = 65535;

// How many groups of cluster culling to start, as the GPU reads it, and how many tasks were asked for
public struct FClusterDispatch
{
    public uint GroupsX;
    public uint GroupsY;
    public uint GroupsZ;
    public uint Reserved;
};

// One indirect indexed draw of one cluster, or of several that follow each other
public struct FClusterDraw
{
    public uint IndexCount;
    public uint InstanceCount;
    public uint FirstIndex;
    public int VertexOffset;
    public uint FirstInstance;
};

// What the culling of clusters reads and writes in one frame of one view
public struct FClusterWork
{
    public FClusterTask* Tasks;
    public FClusterDispatch* Dispatch;
    public FClusterBin* Bins;
    public FClusterDraw* Draws;

    // By draw: which cluster it shows and why it was culled; null unless a debug view asks
    public uint* Shown;

    // By placed mesh a run of bits, one per cluster: those the camera saw last frame, and this frame
    public uint* LastSeen;
    public uint* Seen;

    // How many tasks there is room for
    public uint TaskCapacity;

    // Where the clusters' sections start in the list of visible sections
    public uint FirstVisible;

    // 1 to draw the clusters that the camera culls too, to see which and why
    public uint ShowCulled;
    public uint Unused;

    // How many centimeters a pixel of the camera covers: at any distance, and on top for each centimeter of it
    public float PixelBase;
    public float PixelPerDistance;
};

// Why the camera does not draw a cluster, in the high bits of FClusterWork's Shown
public static const uint ClusterDrawn = 0;
public static const uint ClusterOutside = 1;
public static const uint ClusterFacingAway = 2;
public static const uint ClusterHidden = 3;
public static const uint ClusterReasonShift = 30;

// How far a surface of Primitive in the sphere at Center may stray for View, in the mesh's own centimeters.
// Precise, so that all who ask about the same sphere get the same answer to the last bit
public float GetAllowedError(FCullView View, FPrimitive Primitive, float3 Eye, float3 Center, float Radius)
{
    const float3 Axes = AxisLengths(Primitive);
    precise const float Scale = sqrt(max(Axes.x, max(Axes.y, Axes.z)));
    precise const float Distance = max(length(PlacePoint(Primitive, Eye, Center)) - Radius * Scale, 0.0);
    precise const float Allowed = (View.LodBase + View.LodPerDistance * Distance) / max(Scale, 1e-6);
    return Allowed;
}

// The farthest depth in level Level of the pyramid at Texel
float PyramidDepth(FOcclusion* Occlusion, uint Level, uint2 Texel)
{
    const uint Width = (Occlusion.Size.x + (2u << Level) - 1) >> (Level + 1);
    return Occlusion.Pyramid[Occlusion.LevelStarts[Level / 4][Level % 4] + Texel.y * Width + Texel.x];
}

// True when the box around Sphere, relative to Eye, lies behind what the depth pyramid holds
public bool IsOccluded(FOcclusion* Occlusion, float3 Eye, float4 Sphere)
{
    const float4 Center = float4(Sphere.xyz + Eye - Occlusion.Eye, 1.0);
    const float4 Clip = Transform(Occlusion.ViewProjection, Center);

    // The way the camera looks, and how clip space's axes lie to it
    float4 Rows[3];
    for (uint Row = 0; Row < 3; ++Row)
    {
        const uint From = Row == 2 ? 3 : Row;
        Rows[Row] = float4(Occlusion.ViewProjection[0][From], Occlusion.ViewProjection[1][From],
                           Occlusion.ViewProjection[2][From], 0.0);
    }
    const float3 Ahead = Rows[2].xyz;

    // The depth of its nearest point; not behind anything when that is before the near plane
    const float3 Depths = float3(Occlusion.ViewProjection[0].z, Occlusion.ViewProjection[1].z,
                                 Occlusion.ViewProjection[2].z);
    const float Front = Clip.w - Sphere.w;
    const float FrontDepth = Clip.z - dot(Depths, Ahead) * Sphere.w;
    if (Front <= 0.0 || FrontDepth >= Front)
    {
        return false;
    }
    const float Nearest = FrontDepth / Front;

    // The lines from the eye that touch it on each side, seen from above and from the side
    float2 Low;
    float2 High;
    for (uint Axis = 0; Axis < 2; ++Axis)
    {
        const float Shift = dot(Rows[Axis].xyz, Ahead);
        const float Scale = length(Rows[Axis].xyz - Ahead * Shift);
        const float Aside = (Clip[Axis] - Shift * Clip.w) / Scale;
        const float Touch = sqrt(max(Aside * Aside + Clip.w * Clip.w - Sphere.w * Sphere.w, 0.0));
        Low[Axis] = Shift + Scale * (Aside * Touch - Clip.w * Sphere.w) / (Clip.w * Touch + Aside * Sphere.w);
        High[Axis] = Shift + Scale * (Aside * Touch + Clip.w * Sphere.w) / (Clip.w * Touch - Aside * Sphere.w);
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
public bool IsInView(FCullView View, float4 Sphere)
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
