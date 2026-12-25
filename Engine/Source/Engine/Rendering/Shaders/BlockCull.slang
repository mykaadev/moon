// Culling of blocks of clusters: each group tests up to 64 blocks of one placed mesh for one view, and adds a task
// of the cluster culling for each block that may show something

import Common;
import Culling;
import Instance;
import ShadowPages;

[[vk::push_constant]]
ConstantBuffer<FClusterCullConstants> Constants;

// True when some of the ClusterCount clusters of block Index of Task's section may show
bool MayShow(FClusterTask Task, uint Index, uint ClusterCount)
{
    FClusterWork* Work = Constants.Work;
    const uint ViewIndex = Task.Views & 0xFFFFu;
    const bool bCamera = ViewIndex == 0;
    const FSection Section = Constants.Sections[Task.Section];
    const FPrimitive Primitive = Constants.Primitives[Section.Primitive];
    const FClusterBlock Block = Constants.Batches[Section.Batch].Blocks[Index];
    const FCullView View = Constants.Views[ViewIndex];
    if (!MayShowBlock(View, Primitive, Constants.Eye, Block))
    {
        return false;
    }

    // A view of what is culled shows every cluster, and why
    if (bCamera && Work.ShowCulled != 0)
    {
        return true;
    }
    const float3 Axes = AxisLengths(Primitive);
    const float4 Sphere = float4(PlacePoint(Primitive, Constants.Eye, Block.Center),
                                 Block.Radius * sqrt(max(Axes.x, max(Axes.y, Axes.z)))
                                     + GetSwayReach(Primitive, Constants.WindStrength));
    if (!IsInView(View, Constants.Shadows, Sphere))
    {
        return false;
    }
    if (bCamera && Constants.Pass == 1)
    {
        // The first pass draws only what the camera saw last frame: a bit for each cluster
        const uint Word = Section.SeenClusters + Index * (BlockSize / 32);
        return Work.LastSeen[Word] != 0 || (ClusterCount > 32 && Work.LastSeen[Word + 1] != 0);
    }
    return !(bCamera && Constants.Pass == 2 && IsOccluded(Constants.Occlusion, Constants.Eye, Sphere));
}

[shader("compute")]
[numthreads(64, 1, 1)]
void BlockCullMain(uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    FClusterWork* Work = Constants.Work;
    const uint TaskIndex = Group.y * MostGroupsAcross + Group.x;

    // The last row of groups is seldom full
    if (TaskIndex >= Work.BlockDispatch->Used)
    {
        return;
    }
    const FClusterTask Task = Work.BlockTasks[TaskIndex];
    if (Constants.Counts != nullptr && Local == 0)
    {
        InterlockedAdd(Constants.Counts->BlocksTested, Task.Count);
    }
    if (Local >= Task.Count)
    {
        return;
    }
    const uint Index = Task.First + Local;
    const uint FirstCluster = Index * BlockSize;
    const FBatchDraw Batch = Constants.Batches[Constants.Sections[Task.Section].Batch];
    const uint ClusterCount = min(Batch.ClusterCount - FirstCluster, BlockSize);
    if (!MayShow(Task, Index, ClusterCount))
    {
        return;
    }
    const uint Kept = WaveActiveCountBits(true);
    const uint Before = WavePrefixCountBits(true);
    uint First = 0;
    if (WaveIsFirstLane())
    {
        First = TakePlaces(Work.Dispatch, Kept, 1);
    }
    FClusterTask Added;
    Added.Section = Task.Section;
    Added.First = FirstCluster;
    Added.Count = ClusterCount;
    Added.Views = Task.Views;
    Work.Tasks[WaveReadLaneFirst(First) + Before] = Added;
}
