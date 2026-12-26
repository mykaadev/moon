#include "Application/Objects/MFrameClock.h"

#include "Core/Misc/Libraries/LSystemLibrary.h"

void MFrameClock::Start()
{
    StartTime = LSystemLibrary::GetMonotonicNanoseconds();
    FrameTime = StartTime;
}

void MFrameClock::Skip()
{
    FrameTime = LSystemLibrary::GetMonotonicNanoseconds();
}

float MFrameClock::BeginFrame(bool bLockedStep, float FixedDeltaTime)
{
    const uint64 Now = LSystemLibrary::GetMonotonicNanoseconds();
    const float DeltaTime = bLockedStep ? FixedDeltaTime : LMathLibrary::Min(static_cast<float>(static_cast<double>(Now - FrameTime) / 1.0e9), MaxDeltaTime);
    FrameTime = Now;
    ++WindowFrames;
    WindowTime += DeltaTime;
    if (WindowTime >= FrameRateWindow)
    {
        FrameRate = static_cast<float>(WindowFrames) / WindowTime;
        WindowFrames = 0;
        WindowTime = 0.0f;
    }
    return DeltaTime;
}

int32 MFrameClock::TakeFixedSteps(float DeltaTime, float FixedDeltaTime, int32 MaxSteps)
{
    FixedStepRemainder += DeltaTime;
    int32 Steps = 0;
    while (FixedStepRemainder >= FixedDeltaTime)
    {
        // Too far behind: whole steps beyond the limit are dropped, the fraction stays for blending
        FixedStepRemainder -= FixedDeltaTime;
        Steps += Steps < MaxSteps ? 1 : 0;
    }
    return Steps;
}

double MFrameClock::GetRunSeconds() const
{
    return LSystemLibrary::GetSecondsSince(StartTime);
}
