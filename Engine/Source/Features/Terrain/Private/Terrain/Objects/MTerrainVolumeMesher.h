#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/FTerrainVolumeSet.h"

// Builds the mesh of one chunk that a cave, a tunnel or an arch touches. The squares they leave alone stay as they are. In
// the others the ground is cut into small prisms, each into three tetrahedra, and the surface is laid through those. Where
// it bends sharply, as at the rim of a cellar, the triangles meet on the edge itself. All of it comes from numbers that the chunks beside this one work out in the same way, so no gap opens between them
class MTerrainVolumeMesher final
{
public: // Functions
    /** Ready to build chunk (ChunkX, ChunkY) of ChunkQuads squares a side of Ground, which has volumes */
    MTerrainVolumeMesher(const FTerrainGround& InGround, int32 ChunkX, int32 ChunkY, int32 ChunkQuads);

    MTerrainVolumeMesher(const MTerrainVolumeMesher&) = delete;
    MTerrainVolumeMesher& operator=(const MTerrainVolumeMesher&) = delete;

    /** True when a volume can change the ground of the chunk, or that of the squares around it */
    [[nodiscard]] bool HasVolumes() const { return !Places.IsEmpty(); }

    /** Adds the vertices, triangles and sections of the chunk to Data, around Origin */
    void Build(FMeshData& Data, const FVector& Origin);

private: // Types
    /** An upright line of points: the columns of the fine grid */
    struct FColumn final
    {
        /** Where the ground is on it, and the way the ground faces there */
        FVector Ground;
        FVector Normal = FVector::Up();

        /** True when a square around it can be changed by a volume */
        bool bUsed = false;

        /** Where its layers start in Solid and Changed */
        int32 First = 0;
    };

    /** A point of the grid: its column, and how many cells it is above height 0 */
    struct FCorner final
    {
        int32 Column = 0;
        int32 Layer = 0;
    };

    /** The surface in one tetrahedron: three or four vertices around it, the way a front face turns */
    struct FPolygon final
    {
        uint32 Vertices[4] = {};
        int32 Sides = 0;
    };

    /** A place on a sharp edge */
    struct FSharp final
    {
        FVector Point;
        FVector2 Coordinate;
    };

    /** A vertex on a wall, whose normal is worked out once all are known */
    struct FWall final
    {
        /** Its place among the vertices, and in the terrain's space */
        uint32 Vertex = 0;
        FVector Point;

        /** The line that the surface crosses there: its ends with their places in the grid, and the ground above them */
        FVector Ends[2];
        FVector2 Places[2];
        float Depths[2] = {};

        /** The part of it that the crossing is in, as shares of the line, and the field at both ends of that part */
        float Shares[2] = {0.0f, 1.0f};
        float Solids[2] = {};

        /** The field there, and how it grows, first of the ground alone and then after each volume */
        float Solid = 0.0f;
        FVector Growth;
    };

private: // Functions
    /** Finds the volumes near the chunk, the squares they can change, and the columns and layers around those */
    void FindSquares(int32 ChunkX, int32 ChunkY);

    /** Sets the column at (X, Y) of the fine grid */
    void SetColumn(int32 X, int32 Y);

    /** Works out the field at every point of the used columns */
    void FillField();

    /** Finds the squares whose surface is not the plain ground */
    void FindOpen();

    /** True when no volume changes the ground between the columns A and B, which are neighbors */
    [[nodiscard]] bool IsPlain(int32 A, int32 B) const;

    /** True when the ground of the square at (X, Y), in squares of the terrain, is changed */
    [[nodiscard]] bool IsOpen(int32 X, int32 Y) const;

    /** Adds the ground of a square that no volume changes, with the points that changed ones beside it have */
    void AddPlainSquare(int32 X, int32 Y);

    /** Adds one half of such a square: From has the points of its outer edges in order, the first corner between them */
    void AddFan(const TArray<uint32>& Rim);

    /** Adds the walls, and where it is changed the ground, of the square at (X, Y) */
    void AddOpenSquare(int32 X, int32 Y);

    /** Adds what lies between three columns, in the order of a front face seen from above */
    void AddPrism(int32 A, int32 B, int32 C, bool bHole);

    /** Adds the surface in the tetrahedron between Corners, of which those in the ground are solid */
    void AddTetrahedron(const FCorner (&Corners)[4], const bool (&bSolid)[4]);

    /** Adds the triangles of all the polygons, those over a sharp edge with corners on it */
    void AddPolygons();

    /** Adds the triangles of Polygon, which bends in the middle, whose sides cross sharp edges at Sharps */
    void AddCorner(const FPolygon& Polygon, const TOptional<FSharp> (&Sharps)[4]);

    /** Adds the triangles between the corners Around, from the first of them; those without a surface are left out */
    void AddTriangles(const TArray<uint32>& Around);

    /** Where a sharp edge runs between two vertices beside each other; unset for none */
    [[nodiscard]] TOptional<FSharp> FindSharp(uint32 First, uint32 Second) const;

    /** Point, on the sharp edge between A and B, or where a third side ends that edge before it gets there */
    [[nodiscard]] FVector EndEdge(const FMeshVertex& A, const FMeshVertex& B, const FVector& Point) const;

    /** How deep Point, in the chunk's own space, lies in the ground; negative outside of it */
    [[nodiscard]] float GetSolid(const FVector& Point) const;

    /** How much that grows along each axis at Point */
    [[nodiscard]] FVector GetGrowth(const FVector& Point) const;

    /** The vertex at Sharp, between two vertices beside each other, facing the way that Vertex does, the first of them */
    [[nodiscard]] uint32 GetSharpVertex(const FSharp& Sharp, uint32 Vertex, uint32 Other);

    /** A new vertex at Sharp that faces the way Vertex does and shows what it shows */
    uint32 CopyVertex(const FSharp& Sharp, uint32 Vertex);

    /** Where three planes meet, each through a point and with a normal; unset when they hardly do */
    [[nodiscard]] static TOptional<FVector> Intersect(const FVector (&Points)[3], const FVector (&Normals)[3]);

    /** The vertex where the surface crosses the line between two points of the grid */
    [[nodiscard]] uint32 GetVertex(const FCorner& First, const FCorner& Second);

    /** The vertex where Column meets the ground as it is without volumes */
    [[nodiscard]] uint32 GetGroundVertex(int32 Column);

    /** Adds a vertex at Point, Place columns and rows into the fine grid of the whole terrain */
    uint32 AddVertex(const FVector& Point, const FVector& Normal, FVector2 Place);

    /** The texture coordinate of Place in the fine grid, which goes once over the whole terrain */
    [[nodiscard]] FVector2 GetCoordinate(FVector2 Place) const;

    /** Finds where the surface really crosses the lines of the walls; between two points it may bend */
    void PlaceWalls();

    /** Works out which way the walls face and what they show */
    void FinishWalls();

    /** The number of the point of Corner in the field */
    [[nodiscard]] int32 GetPoint(const FCorner& Corner) const { return Columns[Corner.Column].First + Corner.Layer - FirstLayer; }

    /** The number of the column at (X, Y) of the fine grid of the whole terrain */
    [[nodiscard]] int32 GetColumn(int32 X, int32 Y) const { return (Y - FirstY) * ColumnsAcross + X - FirstX; }

    /** The place of Corner in the grid, for the sides of triangles: where the terrain's own axes point */
    [[nodiscard]] FVector GetGridPlace(const FCorner& Corner) const;

    /** The height of the ground above the point of Corner; above 0 when the point is in the ground */
    [[nodiscard]] float GetDepth(const FCorner& Corner) const;

private: // Variables
    /** The ground, its volumes, and the chunk's first column and row and how many squares it has a side */
    const FTerrainGround& Ground;
    const FTerrainVolumeSet& Set;
    int32 Quads = 0;
    int32 FirstColumn = 0;
    int32 FirstRow = 0;

    /** The volumes near the chunk */
    TArray<const FTerrainVolumePlace*> Places;

    /** The rectangle of squares that they can change, one square around the chunk included: which are, and whose ground is */
    FTerrainRect Squares;
    TArray<uint8> Touched;
    TArray<uint8> Open;

    /** The fine grid over that rectangle: its first column and row in the whole terrain, and its columns row after row */
    int32 FirstX = 0;
    int32 FirstY = 0;
    int32 ColumnsAcross = 0;
    int32 ColumnsDown = 0;
    TArray<FColumn> Columns;

    /** The layers of points: the first, and how many there are */
    int32 FirstLayer = 0;
    int32 Layers = 0;

    /** The field at each point, and what set it: 0 for the ground, else 1 more than the number of a volume in Places */
    TArray<float> Solid;
    TArray<uint8> Changed;

    /** The vertices made so far on the lines between points, and where columns meet the ground */
    TMap<uint64, uint32> OnLines;
    TMap<int32, uint32> OnGround;

    /** What was built: the mesh, the triangles, the walls and the number of the surface that each vertex shows */
    FMeshData* Mesh = nullptr;
    FVector MeshOrigin;
    TArray<uint32> Triangles;
    TArray<FPolygon> Polygons;
    TArray<FWall> Walls;
    TMap<uint64, uint32> OnEdges;
    TArray<int32> Surfaces;

    /** 1 for each vertex on a wall of rough rock, whose edges are never sharp */
    TArray<uint8> Rough;
};
