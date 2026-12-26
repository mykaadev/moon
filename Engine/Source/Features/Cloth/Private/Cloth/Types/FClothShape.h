#pragma once

#include "Cloth/Libraries/LFoursLibrary.h"
#include "Core/CoreMinimal.h"

// What a cloth is made of, worked out once from its mesh: points that move, and what holds them together
struct FClothShape final
{
    /** Four threads that share no point, so all are solved at once. A thread that is left over joins the point behind the last one to itself */
    struct FThreads final
    {
        /** The two points of each */
        int32 A[4] = {};
        int32 B[4] = {};

        /** How far apart they are at rest, in centimeters */
        FFloat4 Length = FFloat4(0.0f);

        /** How much of what is wrong each point makes good: half, all when the other one is held, or nothing when it is held */
        FFloat4 ShareA = FFloat4(0.0f);
        FFloat4 ShareB = FFloat4(0.0f);
    };

    /** Four triangles. One that is left over has the point behind the last one three times */
    struct FTriangles final
    {
        /** The points of each */
        int32 A[4] = {};
        int32 B[4] = {};
        int32 C[4] = {};
    };

    /** How a corner of the mesh sits on its point: its directions, seen from the point's own axes */
    struct FCorner final
    {
        /** The point it moves with */
        int32 Point = 0;

        /** The normal and the tangent, along the point's normal, its thread and across both */
        FVector Normal;
        FVector Tangent;
    };

    /** Where each point is at rest, in the space of the entity but at its scale */
    TArray<FVector> Rest;

    /** By point: 1 when it moves, 0 when the entity holds it */
    TArray<float> Free;

    /** By point: another point close by, which its axes follow */
    TArray<int32> Beside;

    /** By point: the held point that is closest along the cloth, or IndexNone, and how far that is */
    TArray<int32> Anchors;
    TArray<float> AnchorLengths;

    /** By point: how many triangles meet there; none for the points of a part that moves on its own */
    TArray<float> Shares;

    /** Along the triangles' edges, and across each edge from one triangle to the next. The closest to what is held come first */
    TArray<FThreads> Edges;
    TArray<FThreads> Folds;

    /** Three points for each triangle, and the same in fours */
    TArray<int32> Triangles;
    TArray<FTriangles> Fours;

    /** By corner of the mesh */
    TArray<FCorner> Corners;
};
