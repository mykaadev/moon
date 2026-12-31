#pragma once

#include "Cloth/Components/CClothComponent.h"
#include "Cloth/Types/FClothShape.h"

// Makes the shape of a cloth from a mesh, and the corners of the mesh from a cloth
class LClothShapesLibrary final
{
public: // Functions
    LClothShapesLibrary() = delete;

    /** The shape of the body of Data at Scale, held at HeldAt. An error says why it cannot be cloth */
    [[nodiscard]] static TResult<FClothShape> Make(const struct FMeshData& Data, const FVector& Scale, EClothHold HeldAt);

    /** A flat sheet that hangs across Y and Z for a picture of Size, whose corners go from its top left to the right and then down.
     * OutColumns is how many it has across. Its left is at the highest Y, as for a mesh */
    [[nodiscard]] static struct FMeshData MakeSheet(FVector2 Size, int32& OutColumns);

    /** Lays Shape, made from a sheet with Columns, over the picture of Size whose middle is at Middle from its entity, on Plane; a negative size
     * mirrors it */
    static void PlaceSheet(FClothShape& Shape, int32 Columns, FVector2 Size, FVector2 Middle, const struct FScenePlane& Plane);

    /** The picture bent as Points, seen on Plane */
    [[nodiscard]] static TSharedPtr<struct FSpritePose> MakePose(const FClothShape& Shape, TArrayView<const FVector> Points, int32 Columns, const FScenePlane& Plane);

    /** The corners of the mesh of Shape while its points are at Points in the world, for an entity at Transform */
    [[nodiscard]] static TArray<struct FPosedCorner> MakeCorners(const FClothShape& Shape, TArrayView<const FVector> Points, const struct FTransform& Transform);

public: // Variables
    /** The most points that a cloth has */
    static constexpr int32 MostPoints = 8192;

private: // Types
    /** Two points that stay Length apart, in centimeters */
    struct FThread final
    {
        /** The points */
        int32 A = 0;
        int32 B = 0;

        /** How far apart they are at rest */
        float Length = 0.0f;
    };

private: // Functions
    /** Puts corners that are at the same place on one point */
    static void AddPoints(FClothShape& Shape, const FMeshData& Data, const FVector& Scale);

    /** Adds the triangles, and gives the threads along their edges and those across them */
    static void AddTriangles(FClothShape& Shape, const FMeshData& Data, TArray<FThread>& OutEdges, TArray<FThread>& OutFolds);

    /** Marks the points that the entity holds */
    static void Hold(FClothShape& Shape, const FMeshData& Data, EClothHold HeldAt);

    /** Finds the way from each point to the closest held one, and sorts the threads by it */
    static void AddAnchors(FClothShape& Shape, TArray<FThread>& Edges, TArray<FThread>& Folds);

    /** Puts Threads into fours. Of two that share a point, the first one still comes first */
    [[nodiscard]] static TArray<FClothShape::FThreads> MakeFours(const FClothShape& Shape, const TArray<FThread>& Threads);

    /** Notes how each corner of the mesh sits on its point */
    static void AddCorners(FClothShape& Shape, const FMeshData& Data, const FVector& Scale);

    /** The direction that the cloth faces at each of Points */
    [[nodiscard]] static TArray<FVector> GetNormals(const FClothShape& Shape, TArrayView<const FVector> Points);

    /** The axes of the point Index: OutAlong follows its thread, and OutAcross is square to that and to Normal */
    static void GetAxes(const FClothShape& Shape, TArrayView<const FVector> Points, int32 Index, const FVector& Normal, FVector& OutAlong, FVector& OutAcross);
};
