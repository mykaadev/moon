#include "Application/Objects/MLoadWait.h"

MLoadWait::MLoadWait(uint64 InStart, uint64 InMaxNanoseconds)
    : Start(InStart), MaxNanoseconds(InMaxNanoseconds)
{
}

bool MLoadWait::Update(bool bLoading, uint64 Now)
{
    if (bOver)
    {
        return false;
    }
    if (bHolding)
    {
        ++HeldFrames;
    }
    const uint64 Waited = Now > Start ? Now - Start : 0;
    if (bLoading && Waited < MaxNanoseconds)
    {
        bHolding = true;
        return true;
    }
    bHolding = false;
    bOver = true;
    bTimedOut = bLoading;
    Seconds = static_cast<double>(Waited) / 1.0e9;
    return false;
}
