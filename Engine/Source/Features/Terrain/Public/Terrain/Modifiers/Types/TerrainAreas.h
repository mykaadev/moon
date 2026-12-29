#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "Terrain/Modifiers/Types/FTerrainPatch.h"
#include "World/Splines/Objects/MSplinePath.h"

// Where the entity of a terrain modifier is, for its area
struct FTerrainAreaSource final
{
    /** The place of the entity in the terrain's space */
    FTransform Space;

    /** The spline of the entity in the terrain's space; empty without one */
    MSplinePath Spline;
};

// The ground that a terrain modifier works on, seen from above: a kind, to which any module can add types. Its functions
// run on workers, so they only read
struct MSTRUCT(Kind, DisplayName("Terrain Area")) FTerrainArea
{
    virtual ~FTerrainArea() = default;

    /** The box around the area seen from above, in the terrain's space. False when it covers nothing */
    [[nodiscard]] virtual bool GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const;

    /** Sets the Distances, Heights and Places of Patch, whose lists have their size already */
    virtual void Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const;

    /** Lines to draw around the area, each a list of points seen from above in the terrain's space */
    [[nodiscard]] virtual TArray<TArray<FVector2>> GetOutlines(const FTerrainAreaSource& Source) const;
};

// A circle around the entity
struct MSTRUCT(DisplayName("Circle"), Tooltip("A circle around the entity")) FTerrainCircleArea final : public FTerrainArea
{
    /** How far it reaches from the entity; the entity's scale stretches it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Radius = 1000.0f;

    bool GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const override;
    TArray<TArray<FVector2>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// A rectangle around the entity, turned with it
struct MSTRUCT(DisplayName("Box"), Tooltip("A rectangle around the entity, turned with it")) FTerrainBoxArea final : public FTerrainArea
{
    /** How long it is along the entity's X and Y; the entity's scale stretches it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    FVector2 Size = FVector2(2000.0f, 2000.0f);

    bool GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const override;
    TArray<TArray<FVector2>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// A strip along the Spline component of the entity, as wide as its points say
struct MSTRUCT(DisplayName("Along Spline"), Tooltip("A strip along the entity's Spline, as wide as its points say"))
FTerrainSplineArea final : public FTerrainArea
{
    /** How much wider the strip is than the spline, on each side; below 0 for narrower */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Makes the strip wider than the spline on each side, such as for the "
                                                 "banks of a river. Below 0: narrower"))
    float Extra = 0.0f;

    bool GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const override;
    TArray<TArray<FVector2>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// All that the Spline component of the entity goes around, such as a lake or a field
struct MSTRUCT(DisplayName("Inside Spline"), Tooltip("All that the entity's Spline goes around, such as a lake or a field"))
FTerrainInsideArea final : public FTerrainArea
{
    bool GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const override;
    TArray<TArray<FVector2>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// The whole terrain
struct MSTRUCT(DisplayName("Everywhere"), Tooltip("The whole terrain")) FTerrainWholeArea final : public FTerrainArea
{
    bool GetBounds(const FTerrainAreaSource& Source, FVector2& OutMin, FVector2& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, FTerrainPatch& Patch) const override;
};
