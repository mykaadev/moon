#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"

#include "Assets/Meshes/Types/FMeshCornerLevel.h"
#include "Assets/Meshes/Types/FMeshData.h"

float LMeshDetailLibrary::GetAllowedError(TArrayView<const FDetailView> Views, const FVector& Center, float Radius)
{
    float Least = Views.IsEmpty() ? 0.0f : LMathLibrary::MaxFloat;
    for (const FDetailView& View : Views)
    {
        Least = LMathLibrary::Min(Least, View.GetAllowedError(Center, Radius));
    }
    return Least;
}

int32 LMeshDetailLibrary::PickLevel(TArrayView<const float> Errors, float Allowed)
{
    int32 Level = 0;
    while (Level + 1 < Errors.Num() && Errors[Level + 1] <= Allowed)
    {
        ++Level;
    }
    return Level;
}

int32 LMeshDetailLibrary::PickLevel(TArrayView<const float> Errors, float Allowed, int32 Current)
{
    const int32 Wanted = PickLevel(Errors, Allowed);
    return Wanted <= Current ? Wanted : LMathLibrary::Max(PickLevel(Errors, Allowed * (1.0f - Slack)), Current);
}

bool LMeshDetailLibrary::IsClusterShown(const FMeshData& Data, int32 Cluster, const FDetailView& View)
{
    // A group shows its simpler copy as a whole or not at all, so its clusters and that copy ask the same question
    const auto IsSimpler = [&Data, &View](int32 Group)
    {
        const FMeshClusterGroup& Asked = Data.ClusterGroups[Group];
        return Asked.Error <= View.GetAllowedError(Asked.Center, Asked.Radius);
    };
    const FMeshCluster& Shown = Data.Clusters[Cluster];
    return (Shown.Group == -1 || IsSimpler(Shown.Group)) && (Shown.Parent == -1 || !IsSimpler(Shown.Parent));
}

TArray<FMeshClusterBlock> LMeshDetailLibrary::GetClusterBlocks(const FMeshData& Data)
{
    TArray<FMeshClusterBlock> Blocks;
    for (int32 Index = 0; Index < Data.Clusters.Num(); ++Index)
    {
        // The sphere of the group a cluster is in holds that of the group it was made from
        const FMeshCluster& Cluster = Data.Clusters[Index];
        const int32 Group = Cluster.Parent != -1 ? Cluster.Parent : Cluster.Group;
        const FVector DetailCenter = Group != -1 ? Data.ClusterGroups[Group].Center : Cluster.Center;
        const float DetailRadius = Group != -1 ? Data.ClusterGroups[Group].Radius : Cluster.Radius;
        if (Blocks.IsEmpty() || Blocks.Last().Section != Cluster.Section || Blocks.Last().ClusterCount == BlockSize)
        {
            FMeshClusterBlock Added;
            Added.Section = Cluster.Section;
            Added.FirstCluster = Index;
            Added.Center = Cluster.Center;
            Added.Radius = Cluster.Radius;
            Added.DetailCenter = DetailCenter;
            Added.DetailRadius = DetailRadius;
            Added.LeastError = LMathLibrary::MaxFloat;
            Blocks.Add(Added);
        }
        FMeshClusterBlock& Block = Blocks.Last();
        ++Block.ClusterCount;
        Enclose(Block.Center, Block.Radius, Cluster.Center, Cluster.Radius);
        Enclose(Block.DetailCenter, Block.DetailRadius, DetailCenter, DetailRadius);
        const float Simpler = Cluster.Parent != -1 ? Data.ClusterGroups[Cluster.Parent].Error : LMathLibrary::MaxFloat;
        const float Own = Cluster.Group != -1 ? Data.ClusterGroups[Cluster.Group].Error : 0.0f;
        Block.MostError = LMathLibrary::Max(Block.MostError, Simpler);
        Block.LeastError = LMathLibrary::Min(Block.LeastError, Own);
    }
    return Blocks;
}

TArray<float> LMeshDetailLibrary::GetLaterErrors(const FMeshData& Data)
{
    TArray<float> Errors;
    Errors.SetNum(Data.ClusterGroups.Num());
    for (int32 Index = Errors.Num() - 1; Index >= 0; --Index)
    {
        const FMeshClusterGroup& Group = Data.ClusterGroups[Index];
        const bool bLast = Index + 1 == Errors.Num() || Data.ClusterGroups[Index + 1].Section != Group.Section;
        Errors[Index] = bLast ? Group.Error : LMathLibrary::Max(Group.Error, Errors[Index + 1]);
    }
    return Errors;
}

TArray<int32> LMeshDetailLibrary::GetMostShown(const FMeshData& Data)
{
    // The finest of those before a group are the most, as there are never fewer finer clusters than simpler ones in their
    // place. So a cluster counts until all of the finer ones that it stands for are among them too
    TArray<int32> Changes;
    Changes.SetNum(Data.Clusters.Num() + 1);
    for (int32 Index = 0; Index < Data.Clusters.Num(); ++Index)
    {
        ++Changes[Index + 1];
        if (const int32 Group = Data.Clusters[Index].Group; Group != -1)
        {
            const FMeshClusterGroup& Finer = Data.ClusterGroups[Group];
            --Changes[LMathLibrary::Max(Index + 1, Finer.FirstCluster + Finer.ClusterCount)];
        }
    }
    TArray<int32> Most;
    int32 Shown = 0;
    int32 Passed = 0;
    int32 Section = -1;
    for (const FMeshClusterGroup& Group : Data.ClusterGroups)
    {
        // The clusters of a section follow those of the section before it
        for (; Passed <= Group.FirstCluster; ++Passed)
        {
            const bool bNew = Passed < Data.Clusters.Num() && Data.Clusters[Passed].Section != Section;
            Section = bNew ? Data.Clusters[Passed].Section : Section;
            Shown = bNew ? 0 : Shown + Changes[Passed];
        }
        Most.Add(Shown);
    }
    return Most;
}

TArray<float> LMeshDetailLibrary::GetCornerErrors(const FMeshData& Data)
{
    // A cluster shows until a view allows the error of what is simpler, so its corners are needed until then
    TArray<float> Errors;
    Errors.SetNum(Data.Vertices.Num());
    for (const FMeshCluster& Cluster : Data.Clusters)
    {
        if (Data.Sections[Cluster.Section].Part != -1)
        {
            continue;
        }
        const float Simpler = Cluster.Parent != -1 ? Data.ClusterGroups[Cluster.Parent].Error : LMathLibrary::MaxFloat;
        for (int32 Place = 0; Place < Cluster.TriangleCount * 3; ++Place)
        {
            float& Error = Errors[static_cast<int32>(Data.Indices[Cluster.FirstTriangle * 3 + Place])];
            Error = LMathLibrary::Max(Error, Simpler);
        }
    }
    return Errors;
}

TArray<FMeshCornerLevel> LMeshDetailLibrary::GetCornerLevels(const FMeshData& Data)
{
    const TArray<float> Errors = GetCornerErrors(Data);
    int32 Needed = 0;
    bool bInOrder = true;
    for (int32 Corner = 0; Corner < Errors.Num(); ++Corner)
    {
        Needed += Errors[Corner] > 0.0f ? 1 : 0;
        bInOrder = bInOrder && (Corner == 0 || Errors[Corner] <= Errors[Corner - 1]);
    }
    TArray<FMeshCornerLevel> Levels;
    Levels.Emplace().CornerCount = bInOrder && Needed > 0 ? Needed : Data.Vertices.Num();

    // From the last corner to the first, each error is a level once it lets go of enough corners
    for (int32 Count = Needed; bInOrder && Count > 0;)
    {
        const float Error = Errors[Count - 1];
        while (Count > 0 && Errors[Count - 1] <= Error)
        {
            --Count;
        }
        if (Count > 0 && static_cast<float>(Count) <= static_cast<float>(Levels.Last().CornerCount) * CornerShare)
        {
            FMeshCornerLevel& Level = Levels.Emplace();
            Level.Error = Error;
            Level.CornerCount = Count;
        }
    }
    return Levels;
}

int32 LMeshDetailLibrary::PickCornerLevel(TArrayView<const FMeshCornerLevel> Levels, float Allowed, int32 Current)
{
    TArray<float> Errors;
    Errors.Reserve(Levels.Num());
    for (const FMeshCornerLevel& Level : Levels)
    {
        Errors.Add(Level.Error);
    }
    return PickLevel(Errors, Allowed, Current);
}

bool LMeshDetailLibrary::MayShowBlock(const FMeshClusterBlock& Block, const FDetailView& View)
{
    // The near side of the sphere allows least, its far side most
    const float Farthest = (Block.DetailCenter - View.Eye).Length() + Block.DetailRadius;
    const float Least = View.GetAllowedError(Block.DetailCenter, Block.DetailRadius);
    const float Most = View.Base + View.PerDistance * Farthest;
    return Block.MostError > Least * (1.0f - ErrorMargin) && Block.LeastError <= Most * (1.0f + ErrorMargin);
}

void LMeshDetailLibrary::Enclose(FVector& Center, float& Radius, const FVector& Other, float OtherRadius)
{
    // From the far side of one to the far side of the other
    const FVector Way = Other - Center;
    const float Distance = Way.Length();
    if (Distance + Radius <= OtherRadius)
    {
        Center = Other;
        Radius = OtherRadius * SphereMargin;
    }
    else if (Distance + OtherRadius > Radius)
    {
        const float Whole = (Distance + OtherRadius + Radius) * 0.5f;
        Center += Way * ((Whole - Radius) / Distance);
        Radius = Whole * SphereMargin;
    }
}
