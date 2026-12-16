#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"

// Questions about a mesh held on the CPU: where its nodes are, which triangle a line meets
// first, which corners and triangles make the full mesh. Finish prepares a mesh made in code for them
//
//     const int32 Wheel = FMeshes::FindNode(Rover, "Wheel_FL");
//     const FTransform WheelPlace = FMeshes::GetNodeTransform(Rover, Wheel);
//     const int32 Dish = FMeshes::FindPart(Antenna, "part_dish");
//     if (const TOptional<float> Hit = FMeshes::Raycast(Rover, Eye, Forward, 10000.0f)) { ... }
class FMeshes final
{
public: // Functions
    /** The start of the name of a node that moves on its own */
    static constexpr FStringView PartPrefix = "PART_";

    FMeshes() = delete;

    /** Sets Data's box around the corners of the full mesh's body and of each part, builds its tree of boxes around the
     *  body's full triangles, and estimates each level of detail's error when Data does not give them */
    static void Finish(FMeshData& Data);

    /** A round ball of Radius that stands on the origin, its image once around it, with one material */
    [[nodiscard]] static FMeshData MakeBall(float Radius);

    /** How far along the line from Start toward Direction it meets the nearest triangle of the full mesh, from either
     *  side, in lengths of Direction, up to MaxDistance; unset when it meets none. Needs Finish */
    [[nodiscard]] static TOptional<float> Raycast(
        const FMeshData& Data, const FVector& Start, const FVector& Direction, float MaxDistance);

    /** The node called Name among Data's, or -1 when there is none */
    [[nodiscard]] static int32 FindNode(const FMeshData& Data, FStringView Name);

    /** The part called Name among Data's, or -1 when there is none; matched without regard to case or a level of
     *  detail's ending such as _LOD1 */
    [[nodiscard]] static int32 FindPart(const FMeshData& Data, FStringView Name);

    /** The names of Data's parts without a level of detail's ending, parents first */
    [[nodiscard]] static TArray<FString> GetPartNames(const FMeshData& Data);

    /** A part's name for people: Name without PartPrefix, such as "Dish" for PART_Dish */
    [[nodiscard]] static FStringView GetPartDisplayName(FStringView Name);

    /** The number that names a part called Name in a frame, the same for every case and level of detail's ending; never
     *  0, which is the body */
    [[nodiscard]] static uint64 GetPartKey(FStringView Name);

    /** Where Node is in the mesh's space in the rest pose; the identity for -1. Exact while the nodes above it have
     *  even scale */
    [[nodiscard]] static FTransform GetNodeTransform(const FMeshData& Data, int32 Node);

    /** The corners that the full mesh's triangles of the part Part use, once each, in the order they are stored; -1 for
     *  the body, in the mesh's space */
    [[nodiscard]] static TArray<FVector> GetFullMeshPoints(const FMeshData& Data, int32 Part = -1);

    /** The number of each triangle of the full mesh's part Part, or of its body for -1, counting from the first index
     *  in threes; triangles with a corner out of range are left out */
    [[nodiscard]] static TArray<int32> GetFullTriangles(const FMeshData& Data, int32 Part = -1);

    /** The level of detail a node called Name holds: 1 to 7 for a name ending in _LOD1 to _LOD7, else 0 */
    [[nodiscard]] static int32 GetLod(FStringView Name);

    /** True when Section has triangles, all of them within Data's indices */
    [[nodiscard]] static bool HasTriangles(const FMeshData& Data, const FMeshSection& Section);

    /** The levels of detail that Data's sections with triangles name, in order: a section draws as the level where its
     *  own lies here, so a level without triangles leaves no gap */
    [[nodiscard]] static TArray<int32> GetDrawnLevels(const FMeshData& Data);

    /** Where the line enters the box from Min to Max, in lengths of its direction, given one over each part of the
     *  direction; 0 when it starts inside, unset when it misses it within MaxDistance or the box is behind Start */
    [[nodiscard]] static TOptional<float> IntersectBox(const FVector& Start, const FVector& InverseDirection,
        const FVector& Min, const FVector& Max, float MaxDistance);

    /** One over each part of Direction, as IntersectBox takes it; a part of 0 gives the largest float */
    [[nodiscard]] static FVector GetInverse(const FVector& Direction);

    /** The point of the triangle A, B, C nearest to Point; for a triangle without area, the nearest point of its
     *  edges */
    [[nodiscard]] static FVector GetClosestOnTriangle(
        const FVector& Point, const FVector& A, const FVector& B, const FVector& C);

private:
    /** Builds Data's tree of boxes over its triangles in BvhTriangles, which it reorders */
    static void BuildBvh(FMeshData& Data);

    /** Sets the box of the tree's node Node around the triangles from Begin to End of BvhTriangles, and gives the axis
     *  along which their Centers spread most */
    static int32 FitBvhNode(FMeshData& Data, const TArray<FVector>& Centers, int32 Node, int32 Begin, int32 End);

    /** The place of the corner Corner of Data's triangle Triangle */
    [[nodiscard]] static const FVector& GetCorner(const FMeshData& Data, int32 Triangle, int32 Corner);

    /** Sets the box around each of Data's parts, in the part's own space */
    static void FinishParts(FMeshData& Data);

    /** Name without a level of detail's ending such as _LOD1 */
    [[nodiscard]] static FStringView GetBaseName(FStringView Name);

    /** Sets Data's error of each simpler level of detail: the farthest any corner of the body's or a part's level
     *  lies from that piece's full surface, or any of its full corners from the level's surface. Needs the tree of
     *  boxes */
    static void EstimateLodErrors(FMeshData& Data);

    /** A copy of Data holding only the sections of level Level and part Part, as its full body with its tree of
     *  boxes */
    [[nodiscard]] static FMeshData CopyPiece(const FMeshData& Data, int32 Level, int32 Part);

    /** The farthest a sampled corner of From's full body lies from the nearest point of Onto's full body, at most
     *  Reach */
    [[nodiscard]] static float MeasureCorners(const FMeshData& From, const FMeshData& Onto, float Reach);

    /** How far Point is from the nearest point of Data's full body, at most MaxDistance; MaxDistance when the body is
     *  empty. Needs the tree of boxes */
    [[nodiscard]] static float GetSurfaceDistance(const FMeshData& Data, const FVector& Point, float MaxDistance);

    /** The squared distance from Point to the box Node, 0 inside it */
    [[nodiscard]] static float GetBoxDistanceSquared(const FMeshBvhNode& Node, const FVector& Point);

    /** The point of the line from A to B nearest to Point */
    [[nodiscard]] static FVector GetClosestOnSegment(const FVector& Point, const FVector& A, const FVector& B);

    /** Where the line from Start along Direction meets the triangle A, B, C from either side, in lengths of Direction;
     *  unset when it misses or meets it behind Start */
    [[nodiscard]] static TOptional<float> IntersectTriangle(
        const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, const FVector& C);
};
