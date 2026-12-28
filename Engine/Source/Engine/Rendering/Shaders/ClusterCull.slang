// Culling of clusters: each group tests up to 64 clusters of one placed mesh for one view and adds a draw
// for each one the view sees with the detail it needs

import Common;
import Culling;
import Instance;
import ShadowPages;

[[vk::push_constant]]
ConstantBuffer<FClusterCullConstants> Constants;

// Way of the world, turned and scaled back into Primitive's mesh; bTurned is false when it cannot be
float3 ToMesh(FPrimitive Primitive, float3 Way, out bool bTurned)
{
    const float3 X = cross(Primitive.Rows[1].xyz, Primitive.Rows[2].xyz);
    const float3 Y = cross(Primitive.Rows[2].xyz, Primitive.Rows[0].xyz);
    const float3 Z = cross(Primitive.Rows[0].xyz, Primitive.Rows[1].xyz);
    const float Volume = dot(Primitive.Rows[0].xyz, X);

    // A mesh scaled flat has no way back
    const float3 Axes = AxisLengths(Primitive);
    const float Largest = max(Axes.x, max(Axes.y, Axes.z));
    bTurned = abs(Volume) > 1e-6 * Largest * sqrt(Largest);
    return bTurned ? (X * Way.x + Y * Way.y + Z * Way.z) / Volume : float3(0.0);
}

// True when Viewer sees only backs of Cluster, a cluster of Primitive. Asked in the mesh's own space,
// where the cone holds under any scale and when the transform mirrors it
bool FacesAway(FPrimitive Primitive, FCluster Cluster, float4 Viewer)
{
    if (Cluster.ConeCutoff >= 1.0)
    {
        return false;
    }
    bool bTurned;
    const float3 Place = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w) - Constants.Eye;
    const float3 Way = ToMesh(Primitive, Viewer.w > 0.0 ? Viewer.xyz - Place : Viewer.xyz, bTurned);
    const float3 Along = Viewer.w > 0.0 ? Cluster.Center - Way : Way;

    // A little is left over for rounding
    return bTurned
           && dot(Along, Cluster.ConeAxis)
                  >= (Cluster.ConeCutoff + 1e-4) * length(Along) + (Viewer.w > 0.0 ? Cluster.Radius : 0.0);
}

// True when View shows the simpler copy of the group Asked of Batch, a batch of Primitive
bool IsSimpler(FCullView View, FPrimitive Primitive, FBatchDraw Batch, uint Asked)
{
    const FClusterGroup Group = Batch.Groups[Asked];
    return Group.Error <= GetAllowedError(View, Primitive, Batch, Constants.Eye, Group.Center, Group.Radius);
}

// True when View shows Cluster at its level: it is simple enough, and what is simpler strays too far. A group's
// clusters and its simpler copy ask the same question, so one of them shows and no gap opens
bool IsLevelShown(FCullView View, FPrimitive Primitive, FBatchDraw Batch, FCluster Cluster)
{
    return (Cluster.Group == NoGroup || IsSimpler(View, Primitive, Batch, Cluster.Group))
           && (Cluster.Parent == NoGroup || !IsSimpler(View, Primitive, Batch, Cluster.Parent));
}

// Counts what the threads of a wave did in one add per number
void Count(bool bCamera, bool bLast, bool bKept, uint Reason, uint Triangles)
{
    if (Constants.Counts == nullptr)
    {
        return;
    }
    const uint Kept = WaveActiveCountBits(bKept && bCamera);
    const uint KeptTriangles = WaveActiveSum(bKept && bCamera ? Triangles : 0u);
    const uint ShadowKept = WaveActiveCountBits(bKept && !bCamera);
    const bool bWhy = bCamera && bLast;
    const uint Outside = WaveActiveCountBits(bWhy && Reason == ClusterOutside);
    const uint Away = WaveActiveCountBits(bWhy && Reason == ClusterFacingAway);
    const uint Hidden = WaveActiveCountBits(bWhy && Reason == ClusterHidden);
    if (!WaveIsFirstLane())
    {
        return;
    }
    InterlockedAdd(Constants.Counts->Clusters, Kept);
    InterlockedAdd(Constants.Counts->Triangles, KeptTriangles);
    InterlockedAdd(Constants.Counts->ShadowClusters, ShadowKept);
    InterlockedAdd(Constants.Counts->ClustersOutside, Outside);
    InterlockedAdd(Constants.Counts->ClustersFacingAway, Away);
    InterlockedAdd(Constants.Counts->ClustersHidden, Hidden);
}

// By cluster the group tests: its first index plus 1 when it is drawn, else 0
groupshared uint DrawnClusters[64];

// Why a cluster is not drawn, besides what a view of culling shows: a finer or a simpler one takes its place
static const uint ClusterOtherLevel = 4;

// Where the clusters drawn before each one end, so that neighbors in the index buffer are known
groupshared uint IndexEnds[64];

// How far the clusters may lie from the full mesh, in centimeters of the world
groupshared float Strays[64];

// By cluster the group tests: its section, its views, and the blocks of shadow pages it may lie in
groupshared uint3 Owners[64];

// The sphere around Cluster of Primitive, which is Index and drawn by Batch, relative to the eye, with room for the wind
float4 GetSphere(FPrimitive Primitive, uint Index, FBatchDraw Batch, FCluster Cluster)
{
    const float Sway = GetReach(Primitive, Constants.Movements, Index);
    return GetPartSphere(Primitive, Batch, Constants.Eye, Sway, Cluster.Center, Cluster.Radius);
}

// Tests cluster Index of section SectionIndex for Views; gives why it is not drawn, and whether this pass draws it
bool IsDrawn(uint SectionIndex, uint Index, uint Views, out uint Reason)
{
    FClusterWork* Work = Constants.Work;
    Reason = ClusterDrawn;
    const uint ViewIndex = Views & 0xFFFFu;
    const bool bCamera = ViewIndex == 0;
    const FSection Section = Constants.Sections[SectionIndex];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const FBatchDraw Batch = Constants.Batches[Section.Batch];
    const FCluster Cluster = Batch.Clusters[Index];
    const FCullView View = Constants.Views[ViewIndex];
    if (!IsLevelShown(View, Primitive, Batch, Cluster))
    {
        Reason = ClusterOtherLevel;
        return false;
    }
    const float4 Sphere = GetSphere(Primitive, Section.Primitive, Batch, Cluster);

    // Whether it is in view and faces the viewer is the same in both passes of occlusion culling
    if (!IsInView(View, Constants.Shadows, Sphere))
    {
        Reason = ClusterOutside;
    }
    else if ((Batch.ClusterFlags & (bCamera ? ClusterConeCamera : ClusterConeShadow)) != 0
             && !MovesOnGpu(Primitive) && FacesAway(Primitive, Cluster, View.Viewer))
    {
        Reason = ClusterFacingAway;
    }

    // The first pass draws what the camera saw last frame; the second what it did not draw and nothing hides
    bool bKept = Reason == ClusterDrawn;
    if (bKept && bCamera && Constants.Pass != 0)
    {
        const uint Word = Section.SeenClusters + Index / 32;
        const uint Bit = 1u << (Index % 32);
        const bool bSeenBefore = (Work.LastSeen[Word] & Bit) != 0;
        if (Constants.Pass == 1)
        {
            bKept = bSeenBefore;
        }
        else if (IsOccluded(Constants.Occlusion, Constants.Eye, Sphere))
        {
            Reason = ClusterHidden;
            bKept = false;
        }
        else
        {
            InterlockedOr(Work.Seen[Word], Bit);
            bKept = !bSeenBefore || Constants.Occlusion.LastSeen[Section.Primitive] == 0;
        }
    }
    const bool bLast = Constants.Pass != 1;
    Count(bCamera, bLast, bKept, Reason, Cluster.IndexCount / 3);

    // A view of what is culled draws the culled clusters after the others, each with why
    return bKept || (bCamera && bLast && Reason != ClusterDrawn && Work.ShowCulled != 0);
}

// True when the cluster at Local is drawn right after the one before it in the index buffer
bool Follows(uint Local)
{
    return DrawnClusters[Local] != 0 && DrawnClusters[Local] == IndexEnds[Local - 1] + 1
           && all(Owners[Local] == Owners[Local - 1]);
}

// Tests cluster Index of section SectionIndex for Views and adds its draw; nothing when bTested is false
void CullCluster(uint Local, bool bTested, uint SectionIndex, uint Index, uint Views)
{
    FClusterWork* Work = Constants.Work;
    uint Reason = ClusterDrawn;
    bool bDrawn = false;
    if (bTested)
    {
        bDrawn = IsDrawn(SectionIndex, Index, Views, Reason);
        if (Constants.Counts != nullptr)
        {
            const uint Tested = WaveActiveCountBits(true);
            if (WaveIsFirstLane())
            {
                InterlockedAdd(Constants.Counts->ClustersTested, Tested);
            }
        }
    }
    uint FirstIndex = 0;
    IndexEnds[Local] = 0xFFFFFFFFu;
    Strays[Local] = 0.0;
    FShadowBlockRect Blocks = {};
    uint PackedBlocks = 0;
    const uint ShadowLevel = Constants.Views[Views & 0xFFFFu].ShadowLevel;
    if (bDrawn)
    {
        const FSection Section = Constants.Sections[SectionIndex];
        const FBatchDraw Batch = Constants.Batches[Section.Batch];
        const FCluster Cluster = Batch.Clusters[Index];
        FirstIndex = Cluster.FirstIndex;
        if (Cluster.Group != NoGroup)
        {
            const float3 Axes = AxisLengths(Constants.Primitives[Section.Primitive]);
            Strays[Local] = Batch.Groups[Cluster.Group].Error * sqrt(max(Axes.x, max(Axes.y, Axes.z)));
        }
        IndexEnds[Local] = FirstIndex + Cluster.IndexCount;
        if (ShadowLevel != 0)
        {
            const float4 Sphere = GetSphere(Constants.Primitives[Section.Primitive], Section.Primitive, Batch, Cluster);
            Blocks = GetBlockRect(Constants.Shadows, GetShadowRect(Constants.Shadows, ShadowLevel - 1, Sphere));
            PackedBlocks = Blocks.Low.x | (Blocks.Low.y << 5) | (Blocks.High.x << 10) | (Blocks.High.y << 15);
        }
    }
    Owners[Local] = uint3(SectionIndex, Views, PackedBlocks);
    DrawnClusters[Local] = bDrawn ? FirstIndex + 1 : 0;
    GroupMemoryBarrierWithGroupSync();

    // Drawn clusters that follow each other in the index buffer share one draw, which costs the GPU less than a
    // draw for each. A view of clusters must know them apart
    const bool bShown = Work.Shown != nullptr;
    if (!bDrawn || (!bShown && Local > 0 && Follows(Local)))
    {
        return;
    }
    uint Last = Local;
    float Stray = Strays[Local];
    while (!bShown && Last < 63 && Follows(Last + 1))
    {
        ++Last;
        Stray = max(Stray, Strays[Last]);
    }

    // One add for all threads of the wave when their draws go into the same bin, as they mostly do
    const uint Command =
        (Views >> 16) * Constants.BatchCount + Constants.Batches[Constants.Sections[SectionIndex].Batch].Draw;
    const uint Bin = Constants.Commands[Command].Bin;
    if (ShadowLevel != 0)
    {
        AddShadowDraw(Work, Constants.Shadows, Constants.Counts, ShadowLevel - 1, Blocks, SectionIndex, Bin,
                      IndexEnds[Last] - FirstIndex, FirstIndex, Constants.Commands[Command].VertexOffset);
        return;
    }
    uint First = 0;
    if (WaveActiveAllEqual(Bin))
    {
        const uint Starts = WaveActiveCountBits(true);
        const uint Before = WavePrefixCountBits(true);
        if (WaveIsFirstLane())
        {
            InterlockedAdd(Work.Bins[Bin].Count, Starts, First);
        }
        First = WaveReadLaneFirst(First) + Before;
    }
    else
    {
        InterlockedAdd(Work.Bins[Bin].Count, 1u, First);
    }
    const uint Place = Work.Bins[Bin].First + First;
    FClusterDraw Draw;
    Draw.IndexCount = IndexEnds[Last] - FirstIndex;
    Draw.InstanceCount = 1;
    Draw.FirstIndex = FirstIndex;
    Draw.VertexOffset = Constants.Commands[Command].VertexOffset;
    Draw.FirstInstance = Work.FirstVisible + Place;
    Draw.Stray = Stray;
    Work.Draws[Place] = Draw;
    Constants.Visible[Work.FirstVisible + Place] = SectionIndex;
    if (bShown)
    {
        Work.Shown[Place] = Index | (Reason << ClusterReasonShift);
    }
}

// Each group tests the clusters of one task
[shader("compute")]
[numthreads(64, 1, 1)]
void ClusterCullMain(uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    // The last row of groups is seldom full
    FClusterWork* Work = Constants.Work;
    const uint TaskIndex = Group.y * MostGroupsAcross + Group.x;
    FClusterTask Task = {};
    if (TaskIndex < Work.Dispatch->Used)
    {
        Task = Work.Tasks[TaskIndex];
    }
    CullCluster(Local, Local < Task.Count, Task.Section, Task.First + Local, Task.Views);
}

// Each group tests 64 single clusters, of as many meshes as they come from
[shader("compute")]
[numthreads(64, 1, 1)]
void SingleCullMain(uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    FClusterWork* Work = Constants.Work;
    const uint Place = (Group.y * MostGroupsAcross + Group.x) * 64 + Local;
    const bool bTested = Place < Work.SingleDispatch->Used;
    FSingleCluster Single = {};
    if (bTested)
    {
        Single = Work.Singles[Place];
    }
    CullCluster(Local, bTested, Single.Section, Single.Packed & 63u,
                ((Single.Packed >> 6) & 0x1FFFu) | ((Single.Packed >> 19) << 16));
}
