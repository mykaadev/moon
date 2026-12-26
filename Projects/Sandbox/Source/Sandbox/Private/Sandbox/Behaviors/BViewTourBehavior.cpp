#include "Sandbox/Behaviors/BViewTourBehavior.h"

void BViewTourBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    Elapsed += FixedDeltaTime;
    if (Elapsed >= Seconds)
    {
        Elapsed -= Seconds;
        bDue = true;
    }
}

TOptional<FString> BViewTourBehavior::TakeCommand()
{
    if (!bDue || Commands.IsEmpty())
    {
        return {};
    }
    bDue = false;
    const int32 Index = Next % Commands.Num();
    Next = (Index + 1) % Commands.Num();
    return Commands[Index];
}
