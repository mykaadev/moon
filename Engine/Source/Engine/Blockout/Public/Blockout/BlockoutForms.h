#pragma once

#include "Blockout/Data/FBlockoutSolid.h"
#include "CoreMinimal.h"

// A shape that Blockout mode can draw: a kind, to which any module can add types
struct MSTRUCT(DisplayName("Blockout Form")) FBlockoutForm
{
    virtual ~FBlockoutForm() = default;

    /** The shape in a box of Size, which stands on the origin with its middle over it. X goes the way it was drawn */
    [[nodiscard]] virtual FBlockoutSolid Make(const FVector& Size) const;

    /** The lines of its icon in tools, on a square of 24 by 24, as FUIDrawings reads them; empty for a plain one */
    [[nodiscard]] virtual FStringView GetDrawing() const { return {}; }
};

// A box
struct MSTRUCT(DisplayName("Box"), Tooltip("A box: walls, floors, steps and crates")) FBlockoutBox final : public FBlockoutForm
{
    FBlockoutSolid Make(const FVector& Size) const override;
    FStringView GetDrawing() const override
    {
        return "M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z M 4 7.5 L 12 12 L 20 7.5 M 12 12 L 12 21";
    }
};

// A slope from the ground up
struct MSTRUCT(DisplayName("Ramp"), Tooltip("A slope that rises the way you draw it")) FBlockoutRamp final : public FBlockoutForm
{
    FBlockoutSolid Make(const FVector& Size) const override;
    FStringView GetDrawing() const override { return "M 3 19 L 21 19 L 21 7 Z"; }
};

// A flight of stairs
struct MSTRUCT(DisplayName("Stairs"), Tooltip("Stairs that rise the way you draw them")) FBlockoutStairs final : public FBlockoutForm
{
    /** How high each step is at most; as many steps as needed share the whole height */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How high a step is at most. The steps share the whole height evenly"))
    float StepHeight = 20.0f;

    FBlockoutSolid Make(const FVector& Size) const override;
    FStringView GetDrawing() const override
    {
        return "M 3 20 L 3 16 L 8 16 L 8 12 L 13 12 L 13 8 L 18 8 L 18 4 L 21 4 L 21 20 Z";
    }
};

// A round pillar
struct MSTRUCT(DisplayName("Cylinder"), Tooltip("A pillar, round or with a few sides")) FBlockoutCylinder final : public FBlockoutForm
{
    /** How many sides it has around */
    MPROPERTY(EditAnywhere, ClampMin(3), ClampMax(128), Tooltip("How many sides it has around: 6 for a nut, 32 for round"))
    int32 Sides = 24;

    FBlockoutSolid Make(const FVector& Size) const override;
    FStringView GetDrawing() const override
    {
        return "M 5 6 C 5 2.7 19 2.7 19 6 C 19 9.3 5 9.3 5 6 Z M 5 6 L 5 18 C 5 21.3 19 21.3 19 18 L 19 6";
    }
};

// A shape that ends in a tip
struct MSTRUCT(DisplayName("Cone"), Tooltip("A cone, or a pyramid with 4 sides")) FBlockoutCone final : public FBlockoutForm
{
    /** How many sides it has around */
    MPROPERTY(EditAnywhere, ClampMin(3), ClampMax(128), Tooltip("How many sides it has around: 4 for a pyramid, 32 for round"))
    int32 Sides = 24;

    FBlockoutSolid Make(const FVector& Size) const override;
    FStringView GetDrawing() const override
    {
        return "M 4 18 L 12 3 L 20 18 M 4 18 C 4 21.3 20 21.3 20 18 C 20 14.7 4 14.7 4 18 Z";
    }
};

// A wall with a round opening
struct MSTRUCT(DisplayName("Arch"), Tooltip("A wall with a round opening to walk through, along the way you draw it"))
FBlockoutArch final : public FBlockoutForm
{
    /** How thick it is at its sides and its top */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How thick it is at its sides and its top"))
    float Thickness = 50.0f;

    /** How many flat pieces its round part has */
    MPROPERTY(EditAnywhere, ClampMin(2), ClampMax(64), Tooltip("How many flat pieces its round part has"))
    int32 Pieces = 12;

    FBlockoutSolid Make(const FVector& Size) const override;
    FStringView GetDrawing() const override
    {
        return "M 3 20 L 3 4 L 21 4 L 21 20 L 16 20 L 16 14 C 16 8.7 8 8.7 8 14 L 8 20 Z";
    }
};
