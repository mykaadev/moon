#pragma once

#include "Cloth/Types/FClothShape.h"

// Moves a cloth. It is solved in many short parts of a step, which keeps it from stretching like rubber
class LClothStepsLibrary final
{
public: // Functions
    LClothStepsLibrary() = delete;

    /** Puts every point where it is at rest, with the entity at its Place */
    static void Reset(struct FClothState& Cloth);

    /** Takes all of Cloth along from where its entity was to where it is now, such as through a portal */
    static void Carry(FClothState& Cloth, const struct FTransform& From, const FTransform& To);

    /** Moves Cloth on by DeltaTime seconds */
    static void Step(FClothState& Cloth, float DeltaTime);

private: // Types
    /** What a step works on, by point, with one point more for what the fours leave over */
    struct FWork final
    {
        /** Where each point is, was before this part of the step, and how fast it moves */
        TArray<FFloat4> Points;
        TArray<FFloat4> From;
        TArray<FFloat4> Speeds;

        /** The air at each point, how fast that meets the point, and the speed it gives */
        TArray<FFloat4> Air;
        TArray<FFloat4> Meets;
        TArray<FFloat4> Gained;
    };

private: // Functions
    /** Works out the air at each point, with the ripples that make a flag wave */
    static void AddAir(const FClothState& Cloth, FWork& Work);

    /** Adds what gravity and the air do in DeltaTime to the speed of each point */
    static void Push(const FClothState& Cloth, float DeltaTime, FWork& Work);

    /** Pulls the ends of each of Threads together or apart by Share of what is wrong */
    static void Pull(const TArray<FClothShape::FThreads>& Threads, float Share, FFloat4* Points);

    /** Keeps each point no farther from what holds it than the cloth is long */
    static void HoldBack(const FClothShape& Shape, FFloat4* Points);

    /** Takes the points out of Body at Share of the step */
    static void PushOut(const FClothState& Cloth, const struct FClothBody& Body, float Share, FWork& Work);
};
