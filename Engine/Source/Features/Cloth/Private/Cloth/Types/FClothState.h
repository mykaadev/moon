#pragma once

#include "Cloth/Components/CClothComponent.h"
#include "Cloth/Types/FClothShape.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "World/Solids/Interfaces/ISolids.h"

// One cloth while the game runs
struct FClothState final
{
    /** Its entity, and the values of its Cloth */
    FEntity Entity;
    CClothComponent Settings;

    /** The mesh that it moves, or null when it is the picture of a sprite, and the scale it was made for */
    TSharedPtr<const struct FMeshData> Mesh;
    FVector Scale;

    /** The picture that it moves: its size, how far right and down its middle is from the entity, and how many points it has across */
    FVector2 Size;
    FVector2 Middle;
    int32 Columns = 0;

    /** Its shape. Without points it stays as it is */
    FClothShape Shape;

    /** Where each point is after the last step and was one step before, in the world, and how fast it moves */
    TArray<FVector> Points;
    TArray<FVector> Before;
    TArray<FVector> Speeds;

    /** Where its entity is, without its scale, and was one step before */
    FTransform Place;
    FTransform PlaceBefore;

    /** How far from its entity its farthest point is, in centimeters */
    float Reach = 0.0f;

    /** How many teleports of the entity it has followed */
    uint32 Teleports = 0;

    /** The way that ripples in the wind sway a picture: off the plane of the scene. Zero for a mesh, whose ripples sway level with the ground */
    FVector Depth;

    /** What pulls it, in centimeters per second squared */
    FVector Gravity;

    /** The air around it, in centimeters per second, and what it meets */
    FVector Air;
    TArray<FSolidBody> Bodies;

    /** The seconds that ripples go by */
    float Time = 0.0f;

    /** True while it is too far away or out of sight, and does not move, and once it shows that */
    bool bRests = false;
    bool bShown = false;
};
