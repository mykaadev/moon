#include "Meshes/Library/FMeshDetail.h"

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
