#include "Behaviors/MNameTagLoad.h"

#include "Behaviors/MStressGrid.h"
#include "World/MWorld.h"

void MNameTagLoad::OnFixedUpdate(float FixedDeltaTime)
{
    Seconds += FixedDeltaTime;

    // The tagged copies are chosen once, as soon as the grid has placed its copies
    const MStressGrid* const Grid = FindBehavior<MStressGrid>();
    const int32 Copies = Grid ? Grid->GetCopies().Num() : 0;
    if (!Tagged.IsEmpty() || Tags <= 0 || Copies == 0)
    {
        return;
    }
    Tagged.Reserve(FMath::Min(Tags, Copies));
    for (int32 Index = 0; Index < Copies; ++Index)
    {
        if (MStressGrid::IsSpread(Index, Tags, Copies))
        {
            Tagged.Add(Index);
        }
    }
}

float MNameTagLoad::GetTagFill(int32 Index) const
{
    return 0.5f + 0.5f * FMath::Sin(Seconds * 1.5f + static_cast<float>(Index) * 0.7f);
}
