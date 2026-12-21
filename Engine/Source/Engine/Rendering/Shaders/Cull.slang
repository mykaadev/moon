// Culling: adds each section in view to its view's draw lists, with occlusion in two passes. A section
// with clusters becomes tasks for the culling of clusters instead

import Common;
import Culling;
import Instance;
import ShadowPages;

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

    // 0 to cull every view once; 1 and 2 for occlusion culling's passes
    uint Pass;

    // What occlusion culling reads and writes; null without it
    FOcclusion* Occlusion;

    // What the culling of clusters reads and writes; null when no mesh has clusters and none casts a shadow
    FClusterWork* Clusters;

    // The pages of the sun's shadow map; null without shadows
    FShadowPages* Shadows;
};

[[vk::push_constant]]
ConstantBuffer<FCullConstants> Constants;

// True when Batch holds the level that View shows of Primitive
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

// What occlusion culling's second pass finds about a placed mesh
static const uint SeenNot = 0;
static const uint SeenAgain = 1;
static const uint SeenNewly = 2;

// Occlusion culling's second pass: marks Section seen when nothing hides it
uint FindSeen(FOcclusion* Occlusion, FSection Section, float4 Sphere)
{
    const bool bOccluded = IsOccluded(Occlusion, Constants.Eye, Sphere);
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
        return SeenNot;
    }
    InterlockedOr(Occlusion.Seen[Section.Primitive], 1u);
    return Occlusion.LastSeen[Section.Primitive] == 0 ? SeenNewly : SeenAgain;
}

// Up to this many blocks of a mesh go to the cluster culling at once: a test of their own would cost more
static const uint FewBlocks = 2;

// Up to this many clusters of a mesh are tested beside those of other meshes, as a group of their own is mostly empty
static const uint FewClusters = 16;

// How many of Batch's clusters View may show of Primitive: the first ones, as those whose simpler copy is good enough
// even at the nearest point of the mesh come last
uint CountClusters(FCullView View, FPrimitive Primitive, FBatchDraw Batch)
{
    if (Batch.GroupCount == 0)
    {
        return Batch.ClusterCount;
    }
    const float Allowed =
        0.999 * GetAllowedError(View, Primitive, Constants.Eye, Batch.DetailCenter, Batch.DetailRadius);
    uint Low = 0;
    uint High = Batch.GroupCount;
    while (Low < High)
    {
        const uint Middle = (Low + High) / 2;
        if (Batch.Groups[Middle].LaterError > Allowed)
        {
            Low = Middle + 1;
        }
        else
        {
            High = Middle;
        }
    }
    return Low < Batch.GroupCount ? Batch.Groups[Low].FirstCluster : Batch.ClusterCount;
}

// Adds tasks that test the first ClusterCount clusters of section Index of Batch for view View, drawn into view
// Target; false when they do not fit, so the section is drawn whole and nothing goes missing
bool AddTasks(uint View, uint Target, FBatchDraw Batch, uint Index, uint ClusterCount)
{
    FClusterWork* Work = Constants.Clusters;
    const uint Bin = Constants.Commands[Target * Constants.BatchCount + Batch.Draw].Bin;
    const uint BlockCount = (ClusterCount + BlockSize - 1) / BlockSize;
    const uint MostShown = min(ClusterCount, Batch.MostShown);
    uint Before;
    InterlockedAdd(Work.Bins[Bin].Reserved, MostShown, Before);
    bool bFits = Before + MostShown <= Work.Bins[Bin].Capacity;
    if (bFits && ClusterCount <= FewClusters)
    {
        InterlockedAdd(Work.SingleDispatch->Asked, ClusterCount, Before);
        if (Before + ClusterCount <= Work.SingleCapacity)
        {
            const uint Start = TakePlaces(Work.SingleDispatch, ClusterCount, 64);
            for (uint Cluster = 0; Cluster < ClusterCount; ++Cluster)
            {
                FSingleCluster Single;
                Single.Section = Index;
                Single.Packed = Cluster | (View << 6) | (Target << 19);
                Work.Singles[Start + Cluster] = Single;
            }
            return true;
        }
    }
    if (bFits)
    {
        // Every block could need a task, so the tasks that the test of blocks adds always fit
        InterlockedAdd(Work.Dispatch->Asked, BlockCount, Before);
        bFits = Before + BlockCount <= Work.TaskCapacity;
    }
    if (!bFits)
    {
        if (Constants.Counts != nullptr)
        {
            InterlockedAdd(Constants.Counts->ClustersFull, 1);
        }
        return false;
    }
    const bool bBlocks = BlockCount > FewBlocks;
    const uint Total = bBlocks ? BlockCount : ClusterCount;
    const uint TaskCount = (Total + 63) / 64;
    FClusterTask* Tasks = bBlocks ? Work.BlockTasks : Work.Tasks;
    const uint First = TakePlaces(bBlocks ? Work.BlockDispatch : Work.Dispatch, TaskCount, 1);
    for (uint Place = 0; Place < TaskCount; ++Place)
    {
        FClusterTask Task;
        Task.Section = Index;
        Task.First = Place * 64;
        Task.Count = min(Total - Task.First, 64u);
        Task.Views = View | (Target << 16);
        Tasks[First + Place] = Task;
    }
    return true;
}

// Adds section Index to draw Draw of view ViewIndex
void AddToDraw(uint ViewIndex, uint Draw, uint Index)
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
}

// Counts what the camera kept, one add per thread wave
void CountKept(uint Command)
{
    if (Constants.Counts == nullptr)
    {
        return;
    }
    const uint Kept = WaveActiveCountBits(true);
    const uint Triangles = WaveActiveSum(Constants.Commands[Command].IndexCount / 3);
    if (WaveIsFirstLane())
    {
        InterlockedAdd(Constants.Counts->VisibleInstances, Kept);
        InterlockedAdd(Constants.Counts->Triangles, Triangles);
    }
}

// Tests section Index for the view SeenBy, 0 for the camera and else 1 plus a level of shadow pages
void CullSection(uint Index, uint SeenBy)
{
    if (Index >= Constants.Count)
    {
        return;
    }
    const FSection Section = Constants.Sections[Index];
    if (Section.Primitive == FreeSection)
    {
        return;
    }
    const FCullView View = Constants.Views[SeenBy];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const float4 Sphere = float4(Primitive.Sphere.xyz - Constants.Eye, Primitive.Sphere.w);
    if ((Primitive.Flags & View.FlagMask) != View.FlagMatch || Sphere.w < View.MinRadius)
    {
        return;
    }
    FOcclusion* Occlusion = Constants.Occlusion;
    const FBatchDraw Batch = Constants.Draws[Section.Batch];
    const bool bSelene = (Primitive.Flags & InstanceKeepsRoundEdges) == 0;
    const bool bClusters = bSelene && Batch.ClusterCount > 0;

    // The clusters of the full mesh show every level, so levels made by hand are left out
    if (bSelene && (Batch.ClusterFlags & ClusterReplaced) != 0)
    {
        return;
    }

    // A view of what is culled shows the clusters of meshes that are culled whole, too
    const bool bShowCulled = bClusters && SeenBy == 0 && Constants.Pass != 1 && Constants.Clusters.ShowCulled != 0;
    const bool bInView = IsInView(View, Constants.Shadows, Sphere);
    if (!bInView && !bShowCulled)
    {
        return;
    }
    if (!(bSelene && (Batch.ClusterFlags & ClusterLevels) != 0)
        && !IsLevelShown(View, Primitive, Section, Batch, Sphere))
    {
        return;
    }

    // The first pass draws what the camera saw last frame; the second tests the rest
    // All levels of shadow pages share the draws after the camera's
    uint ViewIndex = min(SeenBy, 1u);
    if (Constants.Pass == 1 && SeenBy == 0 && Occlusion.LastSeen[Section.Primitive] == 0)
    {
        return;
    }
    bool bNew = bInView;
    if (Constants.Pass == 2)
    {
        // A mesh seen before may show clusters it did not show then
        const uint Seen = bInView ? FindSeen(Occlusion, Section, Sphere) : SeenNot;
        if (Seen != SeenNewly && !(bClusters && Seen == SeenAgain) && !bShowCulled)
        {
            return;
        }
        bNew = Seen == SeenNewly;
        ViewIndex = Occlusion.SecondView;
    }
    if (bClusters && AddTasks(SeenBy, ViewIndex, Batch, Index, CountClusters(View, Primitive, Batch)))
    {
        if (SeenBy == 0 && bNew && Constants.Counts != nullptr)
        {
            InterlockedAdd(Constants.Counts->VisibleInstances, 1);
        }
        return;
    }
    const uint Command = ViewIndex * Constants.BatchCount + Batch.Draw;
    if (SeenBy != 0)
    {
        const FDrawCommand Whole = Constants.Commands[Command];
        const FShadowRect Rect = GetShadowRect(Constants.Shadows, SeenBy - 1, Sphere);
        AddShadowDraw(Constants.Clusters, Constants.Shadows, Constants.Counts, SeenBy - 1,
                      GetBlockRect(Constants.Shadows, Rect), Index, Whole.Bin, Whole.IndexCount, Whole.FirstIndex,
                      Whole.VertexOffset);
        return;
    }
    AddToDraw(ViewIndex, Batch.Draw, Index);
    CountKept(Command);
}

// The camera, for each section
[shader("compute")]
[numthreads(64, 1, 1)]
void CullMain(uint3 Thread : SV_DispatchThreadID)
{
    CullSection(Thread.x, 0);
}

// The levels of shadow pages that draw something this frame, for each section
[shader("compute")]
[numthreads(64, 1, 1)]
void ShadowCullMain(uint3 Thread : SV_DispatchThreadID)
{
    CullSection(Thread.x, 1 + Constants.Shadows.Counts->DrawnLevels[Thread.y]);
}
