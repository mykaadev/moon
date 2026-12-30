// Culling: adds each section in view to its view's draw lists, with occlusion in two passes. A section
// with clusters becomes tasks for the culling of clusters instead

import Common;
import Culling;
import Instance;
import SceneGroups;
import ShadowPages;

struct FCullConstants
{
    FPrimitive* Primitives;
    FSection* Sections;
    FDrawCommand* Commands;
    uint* Visible;
    FCullView* Views;

    // By batch: its draw and its clusters
    FBatchDraw* Draws;

    // Where culling counts what it lets through; null for no count
    FCullCounts* Counts;

    // How many draws each view has
    uint BatchCount;

    // 0 to cull every view once; 1 and 2 for occlusion culling's passes
    uint Pass;

    // The eye, relative to the world's origin
    float3 Eye;
    uint Unused;

    // The groups of sections, and those among them to test
    FGroupWork* Groups;

    // What occlusion culling reads and writes; null without it
    FOcclusion* Occlusion;

    // What the culling of clusters reads and writes; null when no mesh has clusters and none casts a shadow
    FClusterWork* Clusters;

    // The pages of the sun's shadow map; null without shadows
    FShadowPages* Shadows;

    // By primitive: how the GPU moves it; null when nothing does
    FMovement* Movements;
};

[[vk::push_constant]]
ConstantBuffer<FCullConstants> Constants;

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

// The first group of Batch's clusters from which on View shows none of Primitive, as their simpler copies are good enough even
// at the nearest point of the mesh; the count of groups when it may show all
uint FindEndGroup(FCullView View, FPrimitive Primitive, FBatchDraw Batch)
{
    if (Batch.GroupCount == 0)
    {
        return 0;
    }
    const float Allowed =
        0.999 * GetAllowedError(View, Primitive, Batch, Constants.Eye, Batch.DetailCenter, Batch.DetailRadius);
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
    return Low;
}

// The one cluster of Batch that View shows of Primitive, when it shows no more than one of those before group EndGroup. Such
// clusters are a chain, each a finer copy of the one before it, and each but the first is a group of its own
uint FindOnlyCluster(FCullView View, FPrimitive Primitive, FBatchDraw Batch, uint EndGroup)
{
    uint Finer = EndGroup;
    while (Finer > 0)
    {
        const FClusterGroup Group = Batch.Groups[Finer - 1];
        if (Group.Error > GetAllowedError(View, Primitive, Batch, Constants.Eye, Group.Center, Group.Radius))
        {
            return Group.FirstCluster;
        }
        --Finer;
    }
    return 0;
}

// Draws cluster Index of Batch, the only one that the camera shows of section Section, into view Target; false when it does not fit
bool AddOnlyCluster(uint Target, FPrimitive Primitive, FBatchDraw Batch, uint Section, uint Index)
{
    FClusterWork* Work = Constants.Clusters;
    const FDrawCommand Whole = Constants.Commands[Target * Constants.BatchCount + Batch.Draw];
    uint Before;
    InterlockedAdd(Work.Bins[Whole.Bin].Reserved, 1u, Before);
    if (Before >= Work.Bins[Whole.Bin].Capacity)
    {
        return false;
    }
    const FCluster Cluster = Batch.Clusters[Index];
    if (Constants.Counts != nullptr)
    {
        const uint Drawn = WaveActiveCountBits(true);
        const uint Triangles = WaveActiveSum(Cluster.IndexCount / 3);
        if (WaveIsFirstLane())
        {
            InterlockedAdd(Constants.Counts->Clusters, Drawn);
            InterlockedAdd(Constants.Counts->Triangles, Triangles);
        }
    }
    AddSharedDraw(Work, Constants.Visible, Section, Whole.Bin, Cluster.IndexCount, Cluster.FirstIndex, Whole.VertexOffset,
                  GetStray(Primitive, Batch, Cluster));
    return true;
}

// Adds tasks that test ClusterCount clusters of section Index of Batch, from FirstCluster on, for view View, drawn into view
// Target, which shows MostShown of them at most; false when they do not fit, so the section is drawn whole and nothing goes missing.
// More than FewClusters start at the first one
bool AddTasks(uint View, uint Target, FBatchDraw Batch, uint Index, uint FirstCluster, uint ClusterCount, uint MostShown)
{
    FClusterWork* Work = Constants.Clusters;
    const uint Bin = Constants.Commands[Target * Constants.BatchCount + Batch.Draw].Bin;
    const uint BlockCount = (ClusterCount + BlockSize - 1) / BlockSize;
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
                Single.Packed = (FirstCluster + Cluster) | (View << 6) | (Target << 19);
                Work.Singles[Start + Cluster] = Single;
            }
            return true;
        }
    }
    if (bFits)
    {
        // Every block could need a task, so the tasks that the test of blocks adds always fit
        if (View == 0)
        {
            InterlockedAdd(Work.Dispatch->Asked, BlockCount, Before);
            bFits = Before + BlockCount <= Work.TaskCapacity - Work.ShadowTaskCapacity;
            if (!bFits)
            {
                InterlockedMax(Work.Bins[Work.LackBin].Reserved, Before + BlockCount);
            }
        }
        else
        {
            InterlockedAdd(Work.Dispatch->ShadowAsked, BlockCount, Before);
            bFits = Before + BlockCount <= Work.ShadowTaskCapacity;
            if (!bFits)
            {
                InterlockedMax(Work.Bins[Work.LackBin].Count, Before + BlockCount);
            }
        }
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
    const FSection Section = Constants.Sections[Index];
    const FCullView View = Constants.Views[SeenBy];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const float3 Center = Primitive.Sphere.xyz - Constants.Eye;
    if ((Primitive.Flags & View.FlagMask) != View.FlagMatch || !IsLargeEnough(View, Primitive, Center))
    {
        return;
    }
    const float4 Sphere = float4(Center, Primitive.Sphere.w + GetReach(Primitive, Constants.Movements, Section.Primitive));
    FOcclusion* Occlusion = Constants.Occlusion;
    const FBatchDraw Batch = Constants.Draws[Section.Batch];
    if (SeenBy != 0 && (Batch.ClusterFlags & ClusterNoShadow) != 0)
    {
        return;
    }

    // A cube that keeps its round edges is stretched where it is drawn, out of the spheres of its clusters
    const bool bClusters = (Primitive.Flags & InstanceKeepsRoundEdges) == 0 && Batch.ClusterCount > 0;

    // A view of what is culled shows the clusters of meshes that are culled whole, too
    const bool bShowCulled = bClusters && SeenBy == 0 && Constants.Pass != 1 && Constants.Clusters.ShowCulled != 0;
    const bool bInView = IsInView(View, Constants.Shadows, Sphere);
    if (!bInView && !bShowCulled)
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

    // Most small or far meshes show just one cluster, so the finer and the simpler ones need no test. The camera draws it at once,
    // unless a debug view asks about each cluster. A shadow still tests it, as its own sphere touches fewer pages than that of the mesh
    const uint EndGroup = bClusters ? FindEndGroup(View, Primitive, Batch) : 0;
    const bool bAll = EndGroup == Batch.GroupCount;
    const uint MostShown = bAll ? Batch.MostShown : Batch.Groups[EndGroup].LevelAndShown >> 8;
    const bool bOnlyOne = bClusters && MostShown == 1 && Constants.Clusters.ShowCulled == 0;
    const bool bAtOnce = bOnlyOne && SeenBy == 0 && Constants.Clusters.Shown == nullptr;

    bool bNew = bInView;
    if (Constants.Pass == 2)
    {
        // A mesh seen before may show clusters it did not show then
        const uint Seen = bInView ? FindSeen(Occlusion, Section, Sphere) : SeenNot;
        if (Seen != SeenNewly && !(bClusters && !bAtOnce && Seen == SeenAgain) && !bShowCulled)
        {
            return;
        }
        bNew = Seen == SeenNewly;
        ViewIndex = Occlusion.SecondView;
    }
    bool bAdded = false;
    if (bClusters)
    {
        const uint End = bAll ? Batch.ClusterCount : Batch.Groups[EndGroup].FirstCluster;
        const uint Only = bOnlyOne ? FindOnlyCluster(View, Primitive, Batch, EndGroup) : 0;
        bAdded = bAtOnce ? AddOnlyCluster(ViewIndex, Primitive, Batch, Index, Only)
                         : AddTasks(SeenBy, ViewIndex, Batch, Index, Only, bOnlyOne ? 1 : End, MostShown);
    }
    if (bAdded)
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

// The camera, for each section of a group that it may show
[shader("compute")]
[numthreads(64, 1, 1)]
void CullMain(uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    uint Views;
    const uint Index = FindMember(Constants.Groups->Groups, Constants.Groups->Camera, Group, Local, Views);
    if (Index != NoMember)
    {
        CullSection(Index, 0);
    }
}

// The levels of shadow pages that may show some of a group, for each section of it. Most sections touch none of their pages, so
// the section is read once for all levels
[shader("compute")]
[numthreads(64, 1, 1)]
void ShadowCullMain(uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    uint Views;
    const uint Index = FindMember(Constants.Groups->Groups, Constants.Groups->Shadows, Group, Local, Views);
    if (Index == NoMember)
    {
        return;
    }
    const uint Placed = Constants.Sections[Index].Primitive;
    const FPrimitive Primitive = Constants.Primitives[Placed];
    if ((Primitive.Flags & InstanceCastsShadows) == 0)
    {
        return;
    }
    FShadowPages* Shadows = Constants.Shadows;
    const float4 Sphere = float4(Primitive.Sphere.xyz - Constants.Eye,
                                 Primitive.Sphere.w + GetReach(Primitive, Constants.Movements, Placed));
    for (; Views != 0; Views &= Views - 1)
    {
        const uint View = firstbitlow(Views);
        if (IsLargeEnough(Constants.Views[View], Primitive, Sphere.xyz)
            && TouchesDrawnPage(Shadows, GetShadowRect(Shadows, View - 1, Sphere)))
        {
            CullSection(Index, View);
        }
    }
}
