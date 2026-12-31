#pragma once

#include "Blockout/Types/FBlockoutSolid.h"
#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"

// A shape that Blockout mode can draw: a kind, to which any module can add types
struct MSTRUCT(Kind, DisplayName("Blockout Form")) FBlockoutForm
{
    virtual ~FBlockoutForm() = default;

    /** The shape in a box of Size, which stands on the origin with its middle over it. X goes the way it was drawn */
    [[nodiscard]] virtual FBlockoutSolid Make(const FVector& Size) const;

    /** Its icon in tools */
    [[nodiscard]] virtual FUIIcon GetIcon() const { return EUIIcon::Box; }
};

// A box
struct MSTRUCT(DisplayName("Box"), Tooltip("A box: walls, floors, steps and crates")) FBlockoutBox final : public FBlockoutForm
{
    FBlockoutSolid Make(const FVector& Size) const override;
    FUIIcon GetIcon() const override { return "Blockout.Box"; }
};

// A slope from the ground up
struct MSTRUCT(DisplayName("Ramp"), Tooltip("A slope that rises the way you draw it")) FBlockoutRamp final : public FBlockoutForm
{
    FBlockoutSolid Make(const FVector& Size) const override;
    FUIIcon GetIcon() const override { return "Blockout.Ramp"; }
};

// A flight of stairs
struct MSTRUCT(DisplayName("Stairs"), Tooltip("Stairs that rise the way you draw them")) FBlockoutStairs final : public FBlockoutForm
{
    /** How high each step is at most; as many steps as needed share the whole height */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How high a step is at most. The steps share the whole height evenly"))
    float StepHeight = 20.0f;

    FBlockoutSolid Make(const FVector& Size) const override;
    FUIIcon GetIcon() const override { return "Blockout.Stairs"; }
};

// A round pillar
struct MSTRUCT(DisplayName("Cylinder"), Tooltip("A pillar, round or with a few sides")) FBlockoutCylinder final : public FBlockoutForm
{
    /** How many sides it has around */
    MPROPERTY(EditAnywhere, ClampMin(3), ClampMax(128), Tooltip("How many sides it has around: 6 for a nut, 32 for round"))
    int32 Sides = 24;

    FBlockoutSolid Make(const FVector& Size) const override;
    FUIIcon GetIcon() const override { return "Blockout.Cylinder"; }
};

// A shape that ends in a tip
struct MSTRUCT(DisplayName("Cone"), Tooltip("A cone, or a pyramid with 4 sides")) FBlockoutCone final : public FBlockoutForm
{
    /** How many sides it has around */
    MPROPERTY(EditAnywhere, ClampMin(3), ClampMax(128), Tooltip("How many sides it has around: 4 for a pyramid, 32 for round"))
    int32 Sides = 24;

    FBlockoutSolid Make(const FVector& Size) const override;
    FUIIcon GetIcon() const override { return "Blockout.Cone"; }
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
    FUIIcon GetIcon() const override { return "Blockout.Arch"; }
};
