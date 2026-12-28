#pragma once

#include "Assets/Meshes/Types/FDetailView.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDetailValues.h"

// A view of a frame, as what picks the detail of meshes that follow a pose needs it
struct FPosedView final
{
    /** Where it looks from, relative to the world's origin */
    FVector Eye;

    /** What encloses what it sees, relative to the eye */
    TStaticArray<FPlane, 6> Planes;

    /** How wide its pixels are, by the place relative to the eye, and how many of them a mesh may stray */
    FDetailView Pixel;
    float DetailError = 0.0f;

    /** What each of the detail rules gives in it, by their number */
    TArray<FDetailValues> Values;

    /** Where the sunlight goes, and how far from the eye its shadows reach: 0 without them */
    FVector Sun;
    float ShadowDistance = 0.0f;

    /** How wide the texels of the shadow map may be where it falls, at least and at most */
    FDetailView ShadowTexel;
    float WidestTexel = 0.0f;

    /** How many of those texels a caster may stray */
    float CasterTexels = 0.0f;

    /** The meshes with an outline, by the number their caller gave them: it is drawn around all of their triangles */
    TSet<uint32> Outlined;
};
