#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Moves an entity between its place and one at an offset from it, such as a platform, a lift or a sliding
// door. It goes there and back by itself; with bLoops off it waits until code sends it:
//
//     Door.FindBehavior<MMover>()->GoToEnd();
//
// With a Collider 3D and a Kinematic Body 3D it carries and pushes what it meets
class MMover final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnOriginShifted(const FVector& Offset) override;
    //~ End MBehavior

    /** Goes to the end now, from wherever it is */
    void GoToEnd() { GoTo(1.0f); }

    /** Goes to the start now, from wherever it is */
    void GoToStart() { GoTo(0.0f); }

private: // Functions
    /** Goes to InGoal now: 0 for the start, 1 for the end */
    void GoTo(float InGoal);

    /** Where Progress puts it, in centimeters on its parent */
    [[nodiscard]] FVector ComputeLocation() const;

private: // Variables
    /** Where the end is from the start, in centimeters along its parent's axes */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Where the end is from the start, along the parent's axes"))
    FVector EndOffset = FVector(0.0f, 0.0f, 300.0f);

    /** How long it takes from one end to the other, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.01f), Units("s"))
    float TravelTime = 2.0f;

    /** How long it waits at each end, in seconds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"), EditCondition("bLoops"))
    float WaitTime = 1.0f;

    /** How far along it begins: 0 at the start, 1 at the end */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f),
        Tooltip("0 at the start, 1 at the end. Give several platforms different ones to keep them apart"))
    float StartProgress = 0.0f;

    /** True to go there and back by itself; false to wait for code */
    MPROPERTY(EditAnywhere, Tooltip("Goes there and back. Off waits for code"))
    bool bLoops = true;

    /** Where the start is, in centimeters on its parent */
    FVector Start;

    /** How far along it is in time, from 0 to 1 */
    float Progress = 0.0f;

    /** Where it goes: 0 for the start, 1 for the end */
    float Goal = 0.0f;

    /** How long it still waits, in seconds; below 0 when it is late for the way back */
    float WaitLeft = 0.0f;
};