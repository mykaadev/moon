#include "Sandbox/Behaviors/BNameTagLoadBehavior.h"

#include "Sandbox/Behaviors/BStressGridBehavior.h"
#include "World/Objects/MWorld.h"

void BNameTagLoadBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    Seconds += FixedDeltaTime;

    // The tagged copies are chosen once, as soon as the grid has placed its copies
    const BStressGridBehavior* const Grid = FindBehavior<BStressGridBehavior>();
    const int32 Copies = Grid ? Grid->GetCopies().Num() : 0;
    if (!Tagged.IsEmpty() || Tags <= 0 || Copies == 0)
    {
        return;
    }
    Tagged.Reserve(LMathLibrary::Min(Tags, Copies));
    for (int32 Index = 0; Index < Copies; ++Index)
    {
        if (BStressGridBehavior::IsSpread(Index, Tags, Copies))
        {
            Tagged.Add(Index);
        }
    }
}

float BNameTagLoadBehavior::GetTagFill(int32 Index) const
{
    return 0.5f + 0.5f * LMathLibrary::Sin(Seconds * 1.5f + static_cast<float>(Index) * 0.7f);
}
