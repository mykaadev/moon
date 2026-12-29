#pragma once

#include "Core/CoreMinimal.h"

// Shares the room for the clusters of a frame between the runs of draws
class LClusterRoomLibrary final
{
public: // Functions
    LClusterRoomLibrary() = delete;

    /** How much of Most each run gets, of the Asked that it needs at worst. Used is what each took last time: it comes
     * first, with some to spare, and the rest goes by what is still asked. Used is empty when that is not known */
    [[nodiscard]] static TArray<uint64> Share(TArrayView<const uint64> Asked, TArrayView<const uint64> Used, uint64 Most);

    /** How much room all runs together want: what each used last time and some to spare, never more than Asked. 0 when Used is empty */
    [[nodiscard]] static uint64 GetWanted(TArrayView<const uint64> Asked, TArrayView<const uint64> Used);

    /** Used and half as much again, for what a turn of the camera brings into view before the next answer */
    [[nodiscard]] static uint64 AddSpare(uint64 Used) { return Used + Used / 2; }

private: // Functions
    /** Adds to each of Out its part of Room, by its share of Wanted and never more than that */
    static void Divide(TArrayView<const uint64> Wanted, uint64 Room, TArray<uint64>& Out);
};
