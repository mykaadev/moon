#pragma once

#include "CoreMinimal.h"

// A corner of a triangle as the GPU reads it
struct FDrawVertex final
{
    /** Where it is, in pixels of its target */
    FVector2 Position;

    /** The point of the texture, from 0 to 1 */
    FVector2 TextureCoordinate;

    /** Its color, which multiplies the texture */
    FColor Color;

    /** The texture's place among all textures; 0 is plain white */
    uint32 Texture = 0;
};

// Triangles drawn into one part of the target
struct FDrawBatch final
{
    /** The part of the target drawn into, in pixels; vertex positions count from its top-left corner */
    FVector2 ViewportPosition;
    FVector2 ViewportSize;

    /** The first of its indices */
    uint32 FirstIndex = 0;

    /** How many indices it has: three per triangle */
    uint32 IndexCount = 0;
};

// Drawing into one target, in order
struct FDrawPass final
{
    /** The image drawn into; null for the frame */
    struct FVulkanImage* Target = nullptr;

    /** The color the target is first filled with; unset keeps what it holds */
    TOptional<FColor> Clear;

    /** The triangles, in order */
    TArray<FDrawBatch> Batches;
};

// Everything drawn in a frame, before the GPU sees it
struct FDrawList final
{
    /** The corners of every triangle */
    TArray<FDrawVertex> Vertices;

    /** Three per triangle, each naming a vertex */
    TArray<uint32> Indices;

    /** The passes, in order */
    TArray<FDrawPass> Passes;
};
