#pragma once

#include "Cloth/Components/CClothComponent.h"
#include "Cloth/Types/FClothBody.h"
#include "Cloth/Types/FClothShape.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"
#include "World/Types/FEntity.h"

// One cloth while the game runs
struct FClothState final
{
    /** Its entity, and the values of its Cloth */
    FEntity Entity;
    CClothComponent Settings;

    /** The mesh that it moves, the scale it was made for, and its shape. Without points it stays as it is */
    TSharedPtr<const struct FMeshData> Mesh;
    FVector Scale;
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

    /** What pulls it, in centimeters per second squared */
    FVector Gravity;

    /** The air around it, in centimeters per second, and what it meets */
    FVector Air;
    TArray<FClothBody> Bodies;

    /** The seconds that ripples go by */
    float Time = 0.0f;

    /** True while it is too far away or out of sight, and does not move, and once it shows that */
    bool bRests = false;
    bool bShown = false;
};
