#include "Movers/MMover.h"

#include "Components/Data/Components.h"
#include "Math/Library/FEasing.h"
#include "World/MWorld.h"

void MMover::OnStart()
{
    // At its place at once, so a lift that appears during play sweeps nothing along
    FTransformComponent& Transform = GetEntity().EditComponent<FTransformComponent>();
    Start = Transform.Local.Location;
    Progress = StartProgress;

    // Code may have sent it before its first step, such as a door that a script opens as the level starts
    if (!bSent)
    {
        Goal = Progress < 1.0f ? 1.0f : 0.0f;
        Goal = bLoops ? Goal : Progress;
        WaitLeft = Progress <= 0.0f || Progress >= 1.0f ? WaitTime : 0.0f;
    }
    Transform.Local.Location = ComputeLocation();
    Transform.bTeleport = true;
}

void MMover::OnFixedUpdate(float FixedDeltaTime)
{
    const float Waited = FMath::Min(WaitLeft, FixedDeltaTime);
    WaitLeft -= Waited;
    const float Travel = FMath::Max(TravelTime, 0.01f);
    const float Stride = (FixedDeltaTime - Waited) / Travel;
    const float Rest = FMath::Abs(Goal - Progress);
    if (Stride <= 0.0f || (Rest == 0.0f && !bLoops))
    {
        return;
    }
    Progress = Stride < Rest ? Progress + (Progress < Goal ? Stride : -Stride) : Goal;
    GetEntity().EditComponent<FTransformComponent>().Local.Location = ComputeLocation();
    if (Progress == Goal && bLoops)
    {
        // The time left of this step counts for the wait, so platforms that begin apart stay apart
        Goal = 1.0f - Goal;
        WaitLeft = WaitTime - (Stride - Rest) * Travel;
    }
}

void MMover::OnOriginShifted(const FVector& Offset)
{
    // On a parent with a transform its place does not change
    if (!GetEntity().GetParent().HasComponent<FTransformComponent>())
    {
        Start -= Offset;
    }
}

void MMover::GoTo(float InGoal)
{
    Goal = InGoal;
    WaitLeft = 0.0f;
    bSent = true;
}

FVector MMover::ComputeLocation() const
{
    return Start + EndOffset * FEasing::Apply(EEase::InOutSine, Progress);
}