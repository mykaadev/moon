#pragma once

#include "Core/CoreMinimal.h"

// Which part of a cloth stays with its entity
enum class EClothHold : uint8
{
    TopEdge, // All of its top edge, such as a curtain
    TopCorners, // The two ends of its top edge, such as washing on a line
    SideEdge, // All of its left edge, such as a flag
    SideCorners, // The two ends of its left edge, such as a flag on two ropes
    Nothing, // It falls, such as a cloth onto a table
    Model, // What its model marks: the triangles whose material has the custom property ClothHeld
};

// Lets the entity's mesh or sprite hang and blow like cloth, such as a flag, a curtain or a cape
struct MSTRUCT(DisplayName("Cloth"), Tooltip("Lets the entity's Static Mesh or Sprite hang and blow like cloth. A flat mesh with many small triangles works best")) CClothComponent final
{
    /** What of it stays with the entity */
    MPROPERTY(EditAnywhere, DisplayName("Held At"),
        Tooltip("What stays with the entity: an edge, its two ends, or nothing. Model holds the triangles whose material has the custom "
                "property ClothHeld"))
    EClothHold HeldAt = EClothHold::TopEdge;

    /** How heavy a square meter of it is, in kilograms */
    MPROPERTY(EditAnywhere, Units("kg/m\xC2\xB2"), ClampMin(0.02f), ClampMax(20.0f),
        Tooltip("Kilograms for each square meter: 0.1 is silk, 0.3 a flag, 1 a thick curtain. Wind moves light cloth more"))
    float Weight = 0.3f;

    /** How much it resists folds, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much it resists folds: 0 is silk, 0.5 leather, 1 almost a board"))
    float Stiffness = 0.1f;

    /** How fast it comes to rest, from 0 to 1 */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How fast it comes to rest: 0 swings for long, 1 moves as in honey"))
    float Damping = 0.1f;

    /** How much of the scene's wind it feels */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(10.0f), Tooltip("How much of the scene's Wind it feels: 0 for a curtain indoors"))
    float WindShare = 1.0f;

    /** True to stay outside of the colliders it meets */
    MPROPERTY(EditAnywhere, DisplayName("Collides"), Tooltip("Stays outside of the spheres, capsules and boxes that it meets: what has a Collider 3D, and in a 2D scene a Collider 2D"))
    bool bCollides = true;

    /** How far it stays from colliders, in centimeters */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.1f), ClampMax(100.0f), Units("cm"), EditCondition("bCollides"),
        Tooltip("How far it stays from colliders, so that they do not show through"))
    float Distance = 2.0f;

    /** From how far away it no longer moves, in centimeters */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Units("cm"), Tooltip("From this far away it keeps its shape and costs nothing"))
    float RestsBeyond = 6000.0f;
};
