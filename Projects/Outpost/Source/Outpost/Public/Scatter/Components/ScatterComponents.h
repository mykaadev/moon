#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"
#include "World/FEntityRef.h"

// One kind of mesh that a scatter places: how often it comes up, how large it is, how deep
// it sits in the ground and whether it blocks
struct MSTRUCT(DisplayName("Scatter Mesh")) FScatterMesh final
{
    /** The mesh; empty leaves this kind out */
    MPROPERTY(EditAnywhere, AssetType("Mesh"))
    FAssetId Mesh{};

    /** Its share of the scatter's count, against the other kinds' weights */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Its share of the count, against the other kinds' weights"))
    float Weight = 1.0f;

    /** The smallest and largest scale it is placed at */
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float MinScale = 1.0f;
    MPROPERTY(EditAnywhere, ClampMin(0.01f))
    float MaxScale = 1.0f;

    /** How deep it sits in the ground at scale 1, in centimeters, so it looks embedded rather than set down */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Centimeters into the ground at scale 1; grows with the scale"))
    float Sink = 0.0f;

    /** True to give each one a convex hull collider, so bodies stop at it */
    MPROPERTY(EditAnywhere, Tooltip("A convex hull collider of the mesh, so the rover stops at it"))
    bool bCollides = false;
};

// Scatters meshes over the ground around the entity when the world starts, the same every
// run for the same seed: each lands where a ray down meets the ground's collider, turned to a
// random yaw and leaned with the slope. Slots stand in for a list, which properties cannot hold
struct MSTRUCT(DisplayName("Rock Scatter")) FRockScatterComponent final
{
    /** The entity whose collider the meshes rest on; empty takes any collider */
    MPROPERTY(EditAnywhere, Tooltip("The ground: the entity whose collider the meshes rest on"))
    FEntityRef Ground{};

    /** The size of the square area around the entity, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    FVector2 Area{10000.0f, 10000.0f};

    /** How far in from the area's edge the meshes thin out to none, as a fraction of its half size; above 0 rounds the area */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("The outer part of the area where meshes thin out to none, as a fraction of its half size; above 0 makes the area round"))
    float EdgeFade = 0.0f;

    /** How many meshes it places */
    MPROPERTY(EditAnywhere, ClampMin(0), Tooltip("How many meshes it places; -Rocks=N on the command line sets the total of every scatter"))
    int32 Count = 1000;

    /** The seed: the same seed places the same meshes in the same places */
    MPROPERTY(EditAnywhere)
    int32 Seed = 1;

    /** The steepest ground that gets meshes, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f))
    float MaxSlope = 40.0f;

    /** How many times as dense the meshes are on the steepest allowed ground as on flat ground, as on crater walls */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Density on the steepest allowed ground against flat ground: above 1 gathers meshes on slopes and crater walls"))
    float SteepDensity = 1.0f;

    /** How strongly the meshes gather in clumps with bare ground between them: 0 spreads them evenly */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("0 spreads meshes evenly; 1 gathers them in clumps with bare ground between, as ejecta lies"))
    float Clumping = 0.0f;

    /** How far apart the clumps are, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(100.0f))
    float ClumpSize = 2000.0f;

    /** How the sizes spread between each kind's smallest and largest: 1 evenly, above 1 more small ones */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Tooltip("1 spreads sizes evenly; above 1 makes small ones more common, as in nature"))
    float SizeBias = 1.0f;

    /** How far each mesh leans with the ground: 0 stands upright, 1 follows the slope */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float GroundAlignment = 0.7f;

    /** The most each mesh leans further, at random, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f))
    float MaxTilt = 8.0f;

    /** How much each axis of a mesh's scale varies on its own, as a fraction, so few meshes give many shapes */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(0.9f))
    float ShapeVariation = 0.15f;

    /** The kinds of mesh it places */
    MPROPERTY(EditAnywhere, Category("Meshes"))
    FScatterMesh Mesh1{};
    MPROPERTY(EditAnywhere, Category("Meshes"))
    FScatterMesh Mesh2{};
    MPROPERTY(EditAnywhere, Category("Meshes"))
    FScatterMesh Mesh3{};
    MPROPERTY(EditAnywhere, Category("Meshes"))
    FScatterMesh Mesh4{};
    MPROPERTY(EditAnywhere, Category("Meshes"))
    FScatterMesh Mesh5{};
    MPROPERTY(EditAnywhere, Category("Meshes"))
    FScatterMesh Mesh6{};
};

// An area that every scatter leaves empty, such as the base's cleared ground or a road: a
// circle around the entity, stretched along its forward axis into a strip with round ends
struct MSTRUCT(DisplayName("Scatter Keep Out")) FScatterKeepOutComponent final
{
    /** The radius of the circle, or half the strip's width, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Radius = 1000.0f;

    /** How far the strip goes along the entity's forward axis, in centimeters; 0 for a circle */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Length = 0.0f;
};
