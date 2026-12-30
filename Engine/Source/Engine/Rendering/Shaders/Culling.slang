// What the culling of whole meshes and of their clusters share
module Culling;

import Common;
import DetailRules;
import Instance;
import ShadowPages;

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

    // The least size of what it shows, among all kinds, in pixels
    public float LeastSize;

    // How many centimeters a pixel covers: at any distance, and on top for each centimeter from the eye
    public float PixelBase;
    public float PixelPerDistance;

    // How many of Planes it tests
    public uint PlaneCount;

    // The flags FlagMask must leave
    public uint FlagMatch;

    // 1 plus the level of shadow pages it draws; 0 for the camera
    public uint ShadowLevel;

    uint Unused;

    // With w 1 where it looks from, relative to the eye; with w 0 the direction it looks along
    public float4 Viewer;

    // What each kind gets in it
    public FDetailRule* Rules;
};

// What culling counts
public struct FCullCounts
{
    // The instances the camera sees
    public uint VisibleInstances;

    // The triangles of what the camera sees, and of what the shadow pages draw
    public uint Triangles;
    public uint ShadowTriangles;

    // The draws into shadow pages
    public uint ShadowDraws;

    // The sections the first pass did not draw that the depth pyramid hides, and all those of the groups that it hides
    public uint Occluded;

    // The clusters the camera draws, and those the levels of shadow pages draw
    public uint Clusters;
    public uint ShadowClusters;

    // The camera's clusters that are outside of its view, that face away, and that the pyramid hides
    public uint ClustersOutside;
    public uint ClustersFacingAway;
    public uint ClustersHidden;

    // The sections drawn whole because the lists of clusters were full
    public uint ClustersFull;

    // The clusters tested one by one for every view, and the blocks tested before them
    public uint ClustersTested;
    public uint BlocksTested;

    // The shadow pages drawn, those the camera sees, and those it sees that got no page
    public uint ShadowPagesDrawn;
    public uint ShadowPagesSeen;
    public uint ShadowPagesMissing;

    // The tiles that casters were drawn into for them
    public uint ShadowTiles;

    // The groups whose members were tested for the camera, and for the levels of shadow pages
    public uint Groups;
    public uint ShadowGroups;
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

// Up to 64 clusters, or blocks of clusters, of one section for one view to test
public struct FClusterTask
{
    // The section, and the first cluster or block to test among its own
    public uint Section;
    public uint First;

    // How many clusters or blocks
    public uint Count;

    // The view culling sees in the low 16 bits, and the view it draws into in the high ones
    public uint Views;
};

// One cluster of a mesh that shows only a few, to test beside those of other meshes
public struct FSingleCluster
{
    // The section
    public uint Section;

    // Its place among the section's clusters in the low 6 bits, then 13 bits for the view culling sees and 13 for
    // the view it draws into
    public uint Packed;
};

// The clusters that one run of draws of one view shows
public struct FClusterBin
{
    // Its first draw, which is its first place too, and for how many of each it has room
    public uint First;
    public uint Capacity;

    // How many places its meshes asked for, how many draws show its clusters, and how many places those draws use
    public uint Reserved;
    public uint Count;
    public uint Placed;
};

// The most groups that one side of a compute dispatch can have on every GPU; more go into the next row
public static const uint MostGroupsAcross = 65535;

// How many groups of a culling shader to start, as the GPU reads it
public struct FClusterDispatch
{
    public uint GroupsX;
    public uint GroupsY;
    public uint GroupsZ;

    // How many tasks the groups have, and how many all meshes could need, which must fit
    public uint Used;
    public uint Asked;
    public uint ShadowAsked;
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

// What one copy of a cluster draw of the camera shows. A pixel knows its copy, but not its draw
public struct FClusterPlace
{
    // Where its triangles start among the indices
    public uint FirstIndex;

    // How far they may lie from the full mesh, in centimeters of the world
    public float Stray;
};

// What the culling of clusters reads and writes in one frame of one view
public struct FClusterWork
{
    public FClusterTask* Tasks;
    public FClusterDispatch* Dispatch;

    // The tasks that test whole blocks of clusters, and what starts them
    public FClusterTask* BlockTasks;
    public FClusterDispatch* BlockDispatch;

    // The single clusters to test, and what starts them
    public FSingleCluster* Singles;
    public FClusterDispatch* SingleDispatch;
    public FClusterBin* Bins;
    public FClusterDraw* Draws;
    public FClusterPlace* Places;

    // By place: which cluster it shows and why it was culled; null unless a debug view asks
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

    // How many single clusters there is room for
    public uint SingleCapacity;

    // Which caster goes into which tile of shadow pages, how many there are, and how many there is room for
    public FShadowInstance* ShadowInstances;
    public FShadowInstanceCount* ShadowInstanceCount;
    public uint ShadowCapacity;

    // How many centimeters a pixel of the camera covers: at any distance, and on top for each centimeter of it
    public float PixelBase;
    public float PixelPerDistance;

    // How many of the tasks shadows may take. The others are the camera's, so shadows never hide a mesh
    public uint ShadowTaskCapacity;

    // The bin after those of the runs, which holds how many tasks were asked for when they did not fit: Reserved for the
    // camera's and Count for those of shadows. The next frames make room for them
    public uint LackBin;
};

// What the shaders that cull clusters and blocks of clusters get
public struct FClusterCullConstants
{
    public FPrimitive* Primitives;
    public FSection* Sections;

    // The draws of whole meshes, which know the cluster bin of their run
    public FDrawCommand* Commands;
    public uint* Visible;
    public FCullView* Views;

    // By batch: its clusters
    public FBatchDraw* Batches;

    // Where culling counts what it lets through; null for no count
    public FCullCounts* Counts;

    // What occlusion culling reads and writes; null without it
    public FOcclusion* Occlusion;
    public FClusterWork* Work;

    // 0 to cull every view once; 1 and 2 for occlusion culling's passes
    public uint Pass;

    // How many draws each view has
    public uint BatchCount;

    // The eye, relative to the world's origin
    public float3 Eye;

    // The pages of the sun's shadow map; null without shadows
    public FShadowPages* Shadows;

    // By primitive: how the GPU moves it; null when nothing does
    public FMovement* Movements;
};

// Takes Count places in the list that Dispatch starts groups for, each of GroupSize places, and gives the first
public uint TakePlaces(FClusterDispatch* Dispatch, uint Count, uint GroupSize)
{
    uint First;
    InterlockedAdd(Dispatch->Used, Count, First);
    const uint End = (First + Count + GroupSize - 1) / GroupSize;
    InterlockedMax(Dispatch->GroupsX, min(End, MostGroupsAcross));
    InterlockedMax(Dispatch->GroupsY, (End + MostGroupsAcross - 1) / MostGroupsAcross);
    return First;
}

// Writes the draw at Draw, whose copies take the places from Place on
void WriteCameraDraw(FClusterWork* Work, uint Draw, uint Place, uint Copies, uint IndexCount, uint FirstIndex, int VertexOffset)
{
    FClusterDraw Command;
    Command.IndexCount = IndexCount;
    Command.InstanceCount = Copies;
    Command.FirstIndex = FirstIndex;
    Command.VertexOffset = VertexOffset;
    Command.FirstInstance = Work.FirstVisible + Place;
    Work.Draws[Draw] = Command;
}

// Writes that Place shows the triangles from FirstIndex on of section Section, which lie at most Stray from the full mesh
void WritePlace(FClusterWork* Work, uint* Visible, uint Place, uint Section, uint FirstIndex, float Stray)
{
    FClusterPlace Shows;
    Shows.FirstIndex = FirstIndex;
    Shows.Stray = Stray;
    Work.Places[Place] = Shows;
    Visible[Work.FirstVisible + Place] = Section;
}

// Adds a draw of triangles of section Section, which lie at most Stray from the full mesh, to Bin; gives its place
public uint AddCameraDraw(FClusterWork* Work, uint* Visible, uint Section, uint Bin, uint IndexCount, uint FirstIndex,
                          int VertexOffset, float Stray)
{
    // One add for all threads of the wave when their draws go into the same bin, as they mostly do
    uint Draw = 0;
    uint Place = 0;
    if (WaveActiveAllEqual(Bin))
    {
        const uint Starts = WaveActiveCountBits(true);
        const uint Before = WavePrefixCountBits(true);
        if (WaveIsFirstLane())
        {
            InterlockedAdd(Work.Bins[Bin].Count, Starts, Draw);
            InterlockedAdd(Work.Bins[Bin].Placed, Starts, Place);
        }
        Draw = WaveReadLaneFirst(Draw) + Before;
        Place = WaveReadLaneFirst(Place) + Before;
    }
    else
    {
        InterlockedAdd(Work.Bins[Bin].Count, 1u, Draw);
        InterlockedAdd(Work.Bins[Bin].Placed, 1u, Place);
    }
    Draw += Work.Bins[Bin].First;
    Place += Work.Bins[Bin].First;
    WriteCameraDraw(Work, Draw, Place, 1, IndexCount, FirstIndex, VertexOffset);
    WritePlace(Work, Visible, Place, Section, FirstIndex, Stray);
    return Place;
}

// Like AddCameraDraw, with one draw for all threads of the wave that show the same triangles of the same vertices. Many far copies of
// a mesh do, and one draw with many copies costs the GPU less than a draw for each. A mesh that bends has vertices of its own
public void AddSharedDraw(FClusterWork* Work, uint* Visible, uint Section, uint Bin, uint IndexCount, uint FirstIndex,
                          int VertexOffset, float Stray)
{
    const uint3 Shown = uint3(Bin, FirstIndex, uint(VertexOffset));
    bool bAdded = false;
    while (!bAdded)
    {
        // Each turn adds the draw of the first thread that is left, with all that show the same
        if (all(WaveReadLaneFirst(Shown) == Shown))
        {
            const uint Copies = WaveActiveCountBits(true);
            uint First = 0;
            if (WaveIsFirstLane())
            {
                uint Draw;
                InterlockedAdd(Work.Bins[Bin].Count, 1u, Draw);
                InterlockedAdd(Work.Bins[Bin].Placed, Copies, First);
                First += Work.Bins[Bin].First;
                WriteCameraDraw(Work, Work.Bins[Bin].First + Draw, First, Copies, IndexCount, FirstIndex, VertexOffset);
            }
            WritePlace(Work, Visible, WaveReadLaneFirst(First) + WavePrefixCountBits(true), Section, FirstIndex, Stray);
            bAdded = true;
        }
    }
}

// How far Cluster of Primitive, drawn by Batch, lies from the full mesh at most, in centimeters of the world
public float GetStray(FPrimitive Primitive, FBatchDraw Batch, FCluster Cluster)
{
    if (Cluster.Group == NoGroup)
    {
        return 0.0;
    }
    const float3 Axes = AxisLengths(Primitive);
    return Batch.Groups[Cluster.Group].Error * sqrt(max(Axes.x, max(Axes.y, Axes.z)));
}

// Why the camera does not draw a cluster, in the high bits of FClusterWork's Shown
public static const uint ClusterDrawn = 0;
public static const uint ClusterOutside = 1;
public static const uint ClusterFacingAway = 2;
public static const uint ClusterHidden = 3;
public static const uint ClusterReasonShift = 30;

// How many centimeters a pixel of View covers Distance from the eye
public float GetPixelSize(FCullView View, float Distance)
{
    precise const float Size = View.PixelBase + View.PixelPerDistance * Distance;
    return Size;
}

// True when View draws Primitive, whose middle is at Center from the eye: it is not smaller than its kind may be
public bool IsLargeEnough(FCullView View, FPrimitive Primitive, float3 Center)
{
    return Primitive.Sphere.w >= GetDetailRule(View.Rules, Primitive).LeastSize * GetPixelSize(View, length(Center));
}

// How far a surface of Primitive that is Distance from the eye may stray for View, in centimeters of the world
float GetStrayAllowed(FCullView View, FPrimitive Primitive, float Distance)
{
    precise const float Allowed = GetPixelSize(View, Distance) * GetDetailRule(View.Rules, Primitive).Error;
    return Allowed;
}

// How far a surface of Primitive, drawn by Batch, in the sphere at Center may stray for View, in the mesh's own
// centimeters. All of a mesh in a pose is one sphere, as its parts are where the bones are: then it is as fine
// everywhere and no gap opens. Precise, so that all who ask about the same sphere get the same answer to the last bit
public float GetAllowedError(FCullView View, FPrimitive Primitive, FBatchDraw Batch, float3 Eye, float3 Center,
                             float Radius)
{
    const float3 Axes = AxisLengths(Primitive);
    const bool bPosed = (Batch.ClusterFlags & ClusterPosed) != 0;
    precise const float Scale = sqrt(max(Axes.x, max(Axes.y, Axes.z)));
    const float3 Place = bPosed ? Primitive.Sphere.xyz - Eye : PlacePoint(Primitive, Eye, Center);
    precise const float Distance = max(length(Place) - (bPosed ? Primitive.Sphere.w : Radius * Scale), 0.0);
    precise const float Allowed = GetStrayAllowed(View, Primitive, Distance) / max(Scale, 1e-6);
    return max(Allowed, Batch.LeastError);
}

// True when View may show clusters of Block, a block of Primitive drawn by Batch, that are as fine as it needs
public bool MayShowBlock(FCullView View, FPrimitive Primitive, FBatchDraw Batch, float3 Eye, FClusterBlock Block)
{
    const float Least = GetAllowedError(View, Primitive, Batch, Eye, Block.DetailCenter, Block.DetailRadius);
    if ((Batch.ClusterFlags & ClusterPosed) != 0)
    {
        return Block.MostError > Least && Block.LeastError <= Least;
    }

    // The near side of the sphere allows least, its far side most; a little is left over for rounding
    const float3 Axes = AxisLengths(Primitive);
    const float Scale = sqrt(max(Axes.x, max(Axes.y, Axes.z)));
    const float Farthest = length(PlacePoint(Primitive, Eye, Block.DetailCenter)) + Block.DetailRadius * Scale;
    const float Most = GetStrayAllowed(View, Primitive, Farthest) / max(Scale, 1e-6);
    return Block.MostError > Least * 0.999 && Block.LeastError <= Most * 1.001;
}

// The sphere at Center around a part of Primitive drawn by Batch, relative to Eye, with room for the Sway of the wind. The parts of
// a mesh in a pose are where their bones are, so each gets the sphere around all of it
public float4 GetPartSphere(FPrimitive Primitive, FBatchDraw Batch, float3 Eye, float Sway, float3 Center,
                            float Radius)
{
    if ((Batch.ClusterFlags & ClusterPosed) != 0)
    {
        return float4(Primitive.Sphere.xyz - Eye, Primitive.Sphere.w + Sway);
    }
    const float3 Axes = AxisLengths(Primitive);
    return float4(PlacePoint(Primitive, Eye, Center), Radius * sqrt(max(Axes.x, max(Axes.y, Axes.z))) + Sway);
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

// True when Sphere, relative to the eye, lies at least partly inside every one of View's planes, or for a level of
// shadow pages in one that is drawn
public bool IsInView(FCullView View, FShadowPages* Shadows, float4 Sphere)
{
    if (View.ShadowLevel != 0)
    {
        return TouchesDrawnPage(Shadows, GetShadowRect(Shadows, View.ShadowLevel - 1, Sphere));
    }
    for (uint Plane = 0; Plane < View.PlaneCount; ++Plane)
    {
        if (dot(View.Planes[Plane].xyz, Sphere.xyz) + View.Planes[Plane].w < -Sphere.w)
        {
            return false;
        }
    }
    return true;
}

// The blocks of pages of a level, from Low to High, that Rect touches
public struct FShadowBlockRect
{
    public uint2 Low;
    public uint2 High;
};

public FShadowBlockRect GetBlockRect(FShadowPages* Shadows, FShadowRect Rect)
{
    const int2 Shift = GetBlockShift(Shadows, Rect.Level);
    FShadowBlockRect Blocks;
    Blocks.Low = uint2(Rect.Low + Shift) / uint(ShadowBlockPages);
    Blocks.High = uint2(Rect.High + Shift) / uint(ShadowBlockPages);
    return Blocks;
}

// Adds the draw of triangles of section Section into every one of Blocks of level Level that draws a page this frame, with one draw for
// all threads of the wave that show the same triangles of the same vertices
public void AddShadowDraw(FClusterWork* Work, FShadowPages* Shadows, FCullCounts* Counts, uint Level,
                          FShadowBlockRect Blocks, uint Section, uint Bin, uint IndexCount, uint FirstIndex,
                          int VertexOffset)
{
    uint Count = 0;
    for (uint Row = Blocks.Low.y; Row <= Blocks.High.y; ++Row)
    {
        for (uint Column = Blocks.Low.x; Column <= Blocks.High.x; ++Column)
        {
            const uint Block = Level * ShadowBlocksPerLevel + Row * ShadowBlocksAcross + Column;
            Count += Shadows.Blocks[Block] != 0 ? 1 : 0;
        }
    }
    if (Count == 0)
    {
        return;
    }

    const uint4 Shown = uint4(Bin, FirstIndex, IndexCount, uint(VertexOffset));
    uint First = 0;
    bool bFits = false;
    bool bStarts = false;
    bool bAdded = false;
    while (!bAdded)
    {
        // Each turn adds the draw of the first thread that is left, with all that show the same
        if (all(WaveReadLaneFirst(Shown) == Shown))
        {
            const uint Copies = WaveActiveSum(Count);
            uint Place = 0;
            bStarts = WaveIsFirstLane();
            if (bStarts)
            {
                InterlockedAdd(Work.ShadowInstanceCount->Used, Copies, First);
                InterlockedAdd(Work.Bins[Bin].Count, 1u, Place);
            }
            First = WaveReadLaneFirst(First);
            Place = WaveReadLaneFirst(Place);

            // What does not fit is drawn next frame, with fewer pages at once
            const bool bPlaced = Place < Work.Bins[Bin].Capacity;
            bFits = bPlaced && First + Copies <= Work.ShadowCapacity;
            if (bStarts && bPlaced)
            {
                FClusterDraw Draw;
                Draw.IndexCount = IndexCount;
                Draw.InstanceCount = bFits ? Copies : 0;
                Draw.FirstIndex = FirstIndex;
                Draw.VertexOffset = VertexOffset;
                Draw.FirstInstance = bFits ? First : 0;
                Work.Draws[Work.Bins[Bin].First + Place] = Draw;
            }
            First += WavePrefixSum(Count);
            bAdded = true;
        }
    }
    if (!bFits)
    {
        Work.ShadowInstanceCount->Dropped = 1;
    }
    if (Counts != nullptr)
    {
        const uint Triangles = WaveActiveSum(bFits ? IndexCount / 3 * Count : 0u);
        const uint Draws = WaveActiveCountBits(bFits && bStarts);
        if (WaveIsFirstLane())
        {
            InterlockedAdd(Counts->ShadowTriangles, Triangles);
            InterlockedAdd(Counts->ShadowDraws, Draws);
        }
    }
    if (!bFits)
    {
        return;
    }
    for (uint Row = Blocks.Low.y; Row <= Blocks.High.y; ++Row)
    {
        for (uint Column = Blocks.Low.x; Column <= Blocks.High.x; ++Column)
        {
            const uint Block = Level * ShadowBlocksPerLevel + Row * ShadowBlocksAcross + Column;
            const uint Tile = Shadows.Blocks[Block];
            if (Tile != 0)
            {
                FShadowInstance Instance;
                Instance.Section = Section;
                Instance.Block = Block | ((Tile - 1) << 16);
                Work.ShadowInstances[First++] = Instance;
            }
        }
    }
}
