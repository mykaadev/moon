#include "Meshes/Library/FMeshDetail.h"

#include "Meshes/Data/FMeshData.h"

float FMeshDetail::GetAllowedError(TArrayView<const FDetailView> Views, const FVector& Center, float Radius)
{
    float Least = Views.IsEmpty() ? 0.0f : FMath::MaxFloat;
    for (const FDetailView& View : Views)
    {
        Least = FMath::Min(Least, View.GetAllowedError(Center, Radius));
    }
    return Least;
}

int32 FMeshDetail::PickLevel(TArrayView<const float> Errors, float Allowed)
{
    int32 Level = 0;
    while (Level + 1 < Errors.Num() && Errors[Level + 1] <= Allowed)
    {
        ++Level;
    }
    return Level;
}

int32 FMeshDetail::PickLevel(TArrayView<const float> Errors, float Allowed, int32 Current)
{
    const int32 Wanted = PickLevel(Errors, Allowed);
    return Wanted <= Current ? Wanted : FMath::Max(PickLevel(Errors, Allowed * (1.0f - Slack)), Current);
}

bool FMeshDetail::IsClusterShown(const FMeshData& Data, int32 Cluster, const FDetailView& View)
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
