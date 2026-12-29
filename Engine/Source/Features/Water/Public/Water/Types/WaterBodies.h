#pragma once

#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Types/FMeshPiece.h"
#include "Water/Types/WaterTypes.h"

// The shape of a body of water: a kind, to which any module can add types. All is in the space of its entity. MakePiece
// runs on workers, so it only reads
struct MSTRUCT(Kind, DisplayName("Water Body")) FWaterBody
{
    virtual ~FWaterBody() = default;

    /** The pieces its surface is made in, each with a hash of what MakePiece makes it from; none when it has no surface */
    [[nodiscard]] virtual TArray<FMeshPiece> GetPieces(const FWaterSource& Source) const;

    /** The mesh of piece Piece around that piece's origin, its texture coordinates in meters with V along the flow */
    [[nodiscard]] virtual FMeshData MakePiece(const FWaterSource& Source, int32 Piece) const;

    /** The surface over or under Point seen from above. False where the body has none */
    [[nodiscard]] virtual bool FindSurface(const FWaterSource& Source, FVector2 Point, FWaterSurface& Out) const;

    /** How far Point, seen from above, is from the shore, in centimeters. Without a shore, far */
    [[nodiscard]] virtual float GetShoreDistance(const FWaterSource& Source, FVector2 Point) const;

    /** For a 2D scene seen from the side: cuts through it from one end to the other, along the entity's Y and Z, with Source's Level in them.
     * With none, that scene shows its pieces as they face the viewer */
    [[nodiscard]] virtual TArray<FWaterCut> GetCuts(const FWaterSource& Source) const;
};

// Still water inside the entity's Spline, as high as its lowest point. In a 2D scene seen from the side the spline is its bed, and it is as high
// as the lower end of that
struct MSTRUCT(DisplayName("Lake"),
    Tooltip("Still water inside the entity's Spline, as high as its lowest point. In a 2D scene seen from the side, the Spline is its bed"))
FWaterLake final : public FWaterBody
{
    TArray<FMeshPiece> GetPieces(const FWaterSource& Source) const override;
    FMeshData MakePiece(const FWaterSource& Source, int32 Piece) const override;
    bool FindSurface(const FWaterSource& Source, FVector2 Point, FWaterSurface& Out) const override;
    float GetShoreDistance(const FWaterSource& Source, FVector2 Point) const override;
    TArray<FWaterCut> GetCuts(const FWaterSource& Source) const override;
};

// A flat rectangle of water around the entity, such as a pool or an ocean. In a 2D scene seen from the side it is as wide as its Y
struct MSTRUCT(DisplayName("Rectangle"), Tooltip("Flat water around the entity: a pool, or an ocean with a large size"))
FWaterRectangle final : public FWaterBody
{
    /** How long it is along the entity's X and Y */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How long it is along X and Y. 2,000,000 reaches ten kilometers each way"))
    FVector2 Size = FVector2(2000.0f, 2000.0f);

    /** How deep it is in a 2D scene seen from the side */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How deep it is in a 2D scene seen from the side"))
    float Depth = 500.0f;

    TArray<FMeshPiece> GetPieces(const FWaterSource& Source) const override;
    FMeshData MakePiece(const FWaterSource& Source, int32 Piece) const override;
    bool FindSurface(const FWaterSource& Source, FVector2 Point, FWaterSurface& Out) const override;
    float GetShoreDistance(const FWaterSource& Source, FVector2 Point) const override;
    TArray<FWaterCut> GetCuts(const FWaterSource& Source) const override;
};

// Water that runs along the entity's Spline, from its first point to its last, as wide as its points say. In a 2D scene seen from the side it
// is as deep as that, below the spline
struct MSTRUCT(DisplayName("River"),
    Tooltip("Water that runs along the entity's Spline, from its first point to its last, as wide as the points say. In a 2D scene seen from the side, as deep"))
FWaterRiver final : public FWaterBody
{
    /** How much wider the water is than the spline, on each side; below 0 for narrower */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Makes the water wider than the spline on each side, so it reaches into the banks"))
    float Extra = 100.0f;

    TArray<FMeshPiece> GetPieces(const FWaterSource& Source) const override;
    FMeshData MakePiece(const FWaterSource& Source, int32 Piece) const override;
    bool FindSurface(const FWaterSource& Source, FVector2 Point, FWaterSurface& Out) const override;
    float GetShoreDistance(const FWaterSource& Source, FVector2 Point) const override;
    TArray<FWaterCut> GetCuts(const FWaterSource& Source) const override;

private: // Functions
    /** The places across which the surface of piece Piece is made, in order */
    [[nodiscard]] static TArray<FSplinePlace> GetPlaces(const FWaterSource& Source, int32 Piece);
};

// A sheet of water that shoots off an edge at the entity, along its X, and falls
struct MSTRUCT(DisplayName("Waterfall"), Tooltip("A sheet of water that shoots off an edge at the entity, along its X, and falls"))
FWaterFall final : public FWaterBody
{
    /** How wide the edge is */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Width = 600.0f;

    /** How far it falls */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Drop = 1000.0f;

    /** How fast it leaves the edge; faster water lands farther out */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm/s"), Tooltip("How fast it leaves the edge. Faster water lands farther out"))
    float Speed = 200.0f;

    TArray<FMeshPiece> GetPieces(const FWaterSource& Source) const override;
    FMeshData MakePiece(const FWaterSource& Source, int32 Piece) const override;
};
