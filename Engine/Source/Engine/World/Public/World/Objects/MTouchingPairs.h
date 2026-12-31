#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Containers/Types/TDenseMap.h"
#include "World/Types/FEntity.h"

// The pairs of entities that touch, told shape by shape: a pair of entities with several shapes touches once. The 2D and the 3D
// physics keep theirs in one each
class MTouchingPairs final
{
public: // Types
    /** A touching pair, and how many of their shapes touch */
    struct FPair final
    {
        /** The two entities, in the order they began to touch */
        FEntity A;
        FEntity B;

        /** How many pairs of their shapes touch: two sensors inside each other touch once */
        int32 ShapePairs = 0;
    };

public: // Functions
    /** Starts to take what a step tells; the pairs that ended in the last one are gone after it */
    void StartStep();

    /** Counts one touching pair of shapes of A and B; true when A and B began or stopped touching */
    bool SetTouching(FEntity A, FEntity B, bool bTouching);

    /** Ends each forgotten pair whose shapes did not begin touching again in the step */
    void FinishStep();

    /** The shapes of Entity are gone, and nothing tells of their ends: its pairs count anew in the next step */
    void Forget(FEntity Entity) { Forgotten.Add(Entity); }

    /** One touching pair of shapes of A and B is gone, and nothing tells of its end. They still touch when the next step finds others that do */
    void Lose(FEntity A, FEntity B);

    /** True while A and B touch, in either order */
    [[nodiscard]] bool Contains(FEntity A, FEntity B) const { return Places.Contains(GetKey(A, B)); }

    /** The entities that touch Entity */
    [[nodiscard]] TArray<FEntity> GetTouching(FEntity Entity) const;

    /** The pairs that touch now, in no order that lasts */
    [[nodiscard]] const TArray<FPair>& GetPairs() const { return Pairs; }

    /** The pairs that stopped touching in the last step */
    [[nodiscard]] const TArray<FPair>& GetEnded() const { return Ended; }

private: // Functions
    /** The key of the pair of A and B, the same in either order */
    [[nodiscard]] static uint64 GetKey(FEntity A, FEntity B);

    /** Moves the pair at Place to those that ended; the last one takes its place */
    void End(int32 Place);

private: // Variables
    /** The pairs that touch now */
    TArray<FPair> Pairs;

    /** By key: where the pair is in Pairs */
    TDenseMap<uint64, int32> Places;

    /** The pairs that stopped touching in the last step */
    TArray<FPair> Ended;

    /** The pairs that lost shapes since the last step, and how many */
    TArray<FPair> Lost;

    /** The entities whose shapes went away since the last step */
    TSet<FEntity> Forgotten;

    /** True while the step has pairs that were forgotten */
    bool bForgot = false;
};
