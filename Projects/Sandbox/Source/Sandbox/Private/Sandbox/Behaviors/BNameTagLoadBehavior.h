#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Name tags over Stress Grid copies, as a load for the game's UI; the game draws the tags
class BNameTagLoadBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

    /** The grid's indices of the copies that carry a tag; empty until the grid has placed its copies */
    [[nodiscard]] TArrayView<const int32> GetTagged() const { return Tagged; }

    /** How full copy Index's tag bar is, from 0 to 1 */
    [[nodiscard]] float GetTagFill(int32 Index) const;

private: // Variables
    /** How many copies, spread over the grid, carry a name tag with a bar */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(100000))
    int32 Tags = 0;

    /** The grid's indices of the copies that carry a tag */
    TArray<int32> Tagged;

    /** The seconds of fixed steps the bars have moved */
    float Seconds = 0.0f;
};
