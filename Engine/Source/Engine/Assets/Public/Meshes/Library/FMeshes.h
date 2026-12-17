#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"

// Questions about a mesh held on the CPU: node places, ray hits, corners and triangles
class FMeshes final
{
public: // Functions
    /** The start of the name of a node that moves on its own */
    static constexpr FStringView PartPrefix = "PART_";

    FMeshes() = delete;

    /** Sets Data's box and tree of boxes, and estimates missing level errors */
    static void Finish(FMeshData& Data);

    /** A round ball of Radius that stands on the origin, its image once around it, with one material */
    [[nodiscard]] static FMeshData MakeBall(float Radius);

    /** A cube of Size that stands on the origin, its image whole on each side, with one material */
    [[nodiscard]] static FMeshData MakeBox(float Size);

    /** A flat square of Size on the ground, facing up, with one material */
    [[nodiscard]] static FMeshData MakePlane(float Size);

    /** A cylinder that stands on the origin, its image once around it, with one material */
    [[nodiscard]] static FMeshData MakeCylinder(float Radius, float Height);

    /** The distance, in lengths of Direction, to the nearest full-mesh triangle */
    [[nodiscard]] static TOptional<float> Raycast(
        const FMeshData& Data, const FVector& Start, const FVector& Direction, float MaxDistance);

    /** The node called Name among Data's, or -1 when there is none */
    [[nodiscard]] static int32 FindNode(const FMeshData& Data, FStringView Name);

    /** The part called Name among Data's, or -1; ignores case */
    [[nodiscard]] static int32 FindPart(const FMeshData& Data, FStringView Name);

    /** The names of Data's parts without a level of detail's ending, parents first */
    [[nodiscard]] static TArray<FString> GetPartNames(const FMeshData& Data);

    /** A part's name for people: Name without PartPrefix, such as "Dish" for PART_Dish */
    [[nodiscard]] static FStringView GetPartDisplayName(FStringView Name);

    /** The key of the part called Name, the same at every level of detail; never 0, the body */
    [[nodiscard]] static uint64 GetPartKey(FStringView Name);

    /** Where Node sits in the mesh's space at rest; identity for -1 */
    [[nodiscard]] static FTransform GetNodeTransform(const FMeshData& Data, int32 Node);

    /** The corners of the full mesh's triangles for part Part, once each; -1 is the body */
    [[nodiscard]] static TArray<FVector> GetFullMeshPoints(const FMeshData& Data, int32 Part = -1);

    /** The triangle numbers of the full mesh's part Part (-1 is the body) */
    [[nodiscard]] static TArray<int32> GetFullTriangles(const FMeshData& Data, int32 Part = -1);

    /** The level of detail a node called Name holds, or 0 */
    [[nodiscard]] static int32 GetLod(FStringView Name);

    /** True when Section has triangles, all of them within Data's indices */
    [[nodiscard]] static bool HasTriangles(const FMeshData& Data, const FMeshSection& Section);

    /** The levels of detail that Data's sections with triangles use, in order */
    [[nodiscard]] static TArray<int32> GetDrawnLevels(const FMeshData& Data);

    /** Where the line enters the box, in direction lengths; 0 inside, unset on a miss */
    [[nodiscard]] static TOptional<float> IntersectBox(const FVector& Start, const FVector& InverseDirection,
        const FVector& Min, const FVector& Max, float MaxDistance);

    /** One over each part of Direction, as IntersectBox takes it; a part of 0 gives the largest float */
    [[nodiscard]] static FVector GetInverse(const FVector& Direction);

    /** The point of triangle A, B, C nearest to Point */
    [[nodiscard]] static FVector GetClosestOnTriangle(
        const FVector& Point, const FVector& A, const FVector& B, const FVector& C);

private:
    /** Adds a square around Center that faces Normal, its image's top toward Top */
    static void AddSquare(FMeshData& Data, const FVector& Center, const FVector& Normal, const FVector& Top, float Half);

    /** Adds a flat round face around Center that faces Normal */
    static void AddDisc(FMeshData& Data, const FVector& Center, const FVector& Normal, float Radius);

    /** Gives a shape made in code its one material and section, and finishes it */
    static void FinishShape(FMeshData& Data);

    /** Builds Data's tree of boxes over its triangles in BvhTriangles, which it reorders */
    static void BuildBvh(FMeshData& Data);

    /** Sets the tree node's box around its triangles and returns the axis they spread along most */
    static int32 FitBvhNode(FMeshData& Data, const TArray<FVector>& Centers, int32 Node, int32 Begin, int32 End);

    /** The place of the corner Corner of Data's triangle Triangle */
    [[nodiscard]] static const FVector& GetCorner(const FMeshData& Data, int32 Triangle, int32 Corner);

    /** Sets the box around each of Data's parts, in the part's own space */
    static void FinishParts(FMeshData& Data);

    /** Name without a level of detail's ending such as _LOD1 */
    [[nodiscard]] static FStringView GetBaseName(FStringView Name);

    /** Sets each simpler level's error from the full surface */
    static void EstimateLodErrors(FMeshData& Data);

    /** A copy of Data holding only the sections of level Level and part Part */
    [[nodiscard]] static FMeshData CopyPiece(const FMeshData& Data, int32 Level, int32 Part);

    /** The farthest a sampled corner of From lies from Onto's full body, at most Reach */
    [[nodiscard]] static float MeasureCorners(const FMeshData& From, const FMeshData& Onto, float Reach);

    /** How far Point is from Data's full body, at most MaxDistance; needs the box tree */
    [[nodiscard]] static float GetSurfaceDistance(const FMeshData& Data, const FVector& Point, float MaxDistance);

    /** The squared distance from Point to the box Node, 0 inside it */
    [[nodiscard]] static float GetBoxDistanceSquared(const FMeshBvhNode& Node, const FVector& Point);

    /** The point of the line from A to B nearest to Point */
    [[nodiscard]] static FVector GetClosestOnSegment(const FVector& Point, const FVector& A, const FVector& B);

    /** Where the line meets triangle A, B, C from either side, in Direction lengths */
    [[nodiscard]] static TOptional<float> IntersectTriangle(
        const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, const FVector& C);
};
