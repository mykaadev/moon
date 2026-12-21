// Culling of clusters: each group tests up to 64 clusters of one placed mesh for one view and adds a draw
// for each one the view sees at the level of detail it allows

import Common;
import Culling;
import Instance;

struct FClusterCullConstants
{
    FPrimitive* Primitives;
    FSection* Sections;

    // The draws of whole meshes, which know the cluster bin of their run
    FDrawCommand* Commands;
    uint* Visible;
    FCullView* Views;

    // By batch: its clusters
    FBatchDraw* Batches;

    // Where culling counts what it lets through; null for no count
    FCullCounts* Counts;

    // What occlusion culling reads and writes; null without it
    FOcclusion* Occlusion;
    FClusterWork* Work;

    // 0 to cull every view once; 1 and 2 for occlusion culling's passes
    uint Pass;

    // How many draws each view has
    uint BatchCount;

    // The eye, relative to the world's origin
    float3 Eye;
};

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
    return Group.Error <= GetAllowedError(View, Primitive, Constants.Eye, Group.Center, Group.Radius);
}

// True when View shows Cluster at its level: it is simple enough, and what is simpler strays too far. A group's
// clusters and its simpler copy ask the same question, so one of them shows and no gap opens
bool IsLevelShown(FCullView View, FPrimitive Primitive, FBatchDraw Batch, FCluster Cluster)
{
    return (Cluster.Group == NoGroup || IsSimpler(View, Primitive, Batch, Cluster.Group))
           && (Cluster.Parent == NoGroup || !IsSimpler(View, Primitive, Batch, Cluster.Parent));
}

// Counts what the group did in one add per number
void Count(bool bCamera, bool bLast, bool bKept, uint Reason, uint Triangles)
{
    if (Constants.Counts == nullptr)
    {
        return;
    }
    const uint Kept = WaveActiveCountBits(bKept);
    const uint KeptTriangles = WaveActiveSum(bKept ? Triangles : 0u);
    const uint Outside = WaveActiveCountBits(Reason == ClusterOutside);
    const uint Away = WaveActiveCountBits(Reason == ClusterFacingAway);
    const uint Hidden = WaveActiveCountBits(Reason == ClusterHidden);
    if (!WaveIsFirstLane())
    {
        return;
    }
    if (!bCamera)
    {
        InterlockedAdd(Constants.Counts->ShadowClusters, Kept);
        InterlockedAdd(Constants.Counts->ShadowTriangles, KeptTriangles);
        return;
    }
    InterlockedAdd(Constants.Counts->Clusters, Kept);
    InterlockedAdd(Constants.Counts->Triangles, KeptTriangles);
    if (bLast)
    {
        InterlockedAdd(Constants.Counts->ClustersOutside, Outside);
        InterlockedAdd(Constants.Counts->ClustersFacingAway, Away);
        InterlockedAdd(Constants.Counts->ClustersHidden, Hidden);
    }
}

// By cluster of the group's task: its first index plus 1 when it is drawn, else 0
groupshared uint DrawnClusters[64];

// Why a cluster is not drawn, besides what a view of culling shows: another level of detail takes its place
static const uint ClusterOtherLevel = 4;

// Where the clusters drawn before each one end, so that neighbors in the index buffer are known
groupshared uint IndexEnds[64];

// Tests the cluster at Local of Task; gives why it is not drawn, and whether this pass draws it
bool IsDrawn(FClusterTask Task, uint Local, out uint Reason)
{
    FClusterWork* Work = Constants.Work;
    Reason = ClusterDrawn;
    const uint ViewIndex = Task.Views & 0xFFFFu;
    const bool bCamera = ViewIndex == 0;
    const FSection Section = Constants.Sections[Task.Section];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const FBatchDraw Batch = Constants.Batches[Section.Batch];
    const uint Index = Task.FirstCluster + Local;
    const FCluster Cluster = Batch.Clusters[Index];
    const FCullView View = Constants.Views[ViewIndex];
    if (!IsLevelShown(View, Primitive, Batch, Cluster))
    {
        Reason = ClusterOtherLevel;
        return false;
    }
    const float3 Axes = AxisLengths(Primitive);
    const float4 Sphere = float4(PlacePoint(Primitive, Constants.Eye, Cluster.Center),
                                 Cluster.Radius * sqrt(max(Axes.x, max(Axes.y, Axes.z))));

    // Whether it is in view and faces the viewer is the same in both passes of occlusion culling
    if (!IsInView(View, Sphere))
    {
        Reason = ClusterOutside;
    }
    else if ((Batch.ClusterFlags & (bCamera ? ClusterConeCamera : ClusterConeShadow)) != 0
             && FacesAway(Primitive, Cluster, View.Viewer))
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
    return DrawnClusters[Local] != 0 && DrawnClusters[Local] == IndexEnds[Local - 1] + 1;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void ClusterCullMain(uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    FClusterWork* Work = Constants.Work;
    const uint TaskIndex = Group.y * MostGroupsAcross + Group.x;

    // The last row of groups is seldom full
    FClusterTask Task = {};
    if (TaskIndex < min(Work.Dispatch->Reserved, Work.TaskCapacity))
    {
        Task = Work.Tasks[TaskIndex];
    }
    uint Reason = ClusterDrawn;
    bool bDrawn = false;
    if (Local < Task.Count)
    {
        bDrawn = IsDrawn(Task, Local, Reason);
    }
    const FBatchDraw Batch = Constants.Batches[Constants.Sections[Task.Section].Batch];
    const uint Index = Task.FirstCluster + Local;
    uint FirstIndex = 0;
    IndexEnds[Local] = 0xFFFFFFFFu;
    if (bDrawn)
    {
        const FCluster Cluster = Batch.Clusters[Index];
        FirstIndex = Cluster.FirstIndex;
        IndexEnds[Local] = FirstIndex + Cluster.IndexCount;
    }
    DrawnClusters[Local] = bDrawn ? FirstIndex + 1 : 0;
    GroupMemoryBarrierWithGroupSync();

    // Drawn clusters that follow each other in the index buffer share one draw, which costs the GPU less than a
    // draw for each. A view of clusters must know them apart
    const bool bShown = Work.Shown != nullptr;
    const bool bStarts = bDrawn && (bShown || Local == 0 || !Follows(Local));
    const uint Starts = WaveActiveCountBits(bStarts);
    const uint Before = WavePrefixCountBits(bStarts);
    const uint Command = (Task.Views >> 16) * Constants.BatchCount + Batch.Draw;
    const uint Bin = Constants.Commands[Command].Bin;
    uint First = 0;
    if (WaveIsFirstLane() && Starts > 0)
    {
        InterlockedAdd(Work.Bins[Bin].Count, Starts, First);
    }
    First = WaveReadLaneFirst(First);
    if (!bStarts)
    {
        return;
    }
    uint Last = Local;
    while (!bShown && Last < 63 && Follows(Last + 1))
    {
        ++Last;
    }
    const uint Place = Work.Bins[Bin].First + First + Before;
    FClusterDraw Draw;
    Draw.IndexCount = IndexEnds[Last] - FirstIndex;
    Draw.InstanceCount = 1;
    Draw.FirstIndex = FirstIndex;
    Draw.VertexOffset = Constants.Commands[Command].VertexOffset;
    Draw.FirstInstance = Work.FirstVisible + Place;
    Work.Draws[Place] = Draw;
    Constants.Visible[Work.FirstVisible + Place] = Task.Section;
    if (Work.Shown != nullptr)
    {
        Work.Shown[Place] = Index | (Reason << ClusterReasonShift);
    }
}
