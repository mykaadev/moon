#pragma once

#include "CoreMinimal.h"
#include "Math/FLinearColor.h"
#include "Math/FMatrix44.h"
#include "Rendering/RenderingTypes.h"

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

// One run of a mesh's triangles, placed in the world
struct FDrawMesh final
{
    /** The mesh's corners and indices */
    const struct FVulkanBuffer* Vertices = nullptr;
    const struct FVulkanBuffer* Indices = nullptr;

    /** The run's indices */
    uint32 FirstIndex = 0;
    uint32 IndexCount = 0;

    /** Mesh to world space, relative to the eye */
    FMatrix44 World;

    /** The sphere around the mesh, in its own space */
    FVector BoundsCenter;
    float BoundsRadius = 0.0f;

    /** How its surface looks */
    FLinearColor BaseColor;
    FLinearColor Emissive;
    float Metallic = 0.0f;
    float Roughness = 0.5f;

    /** Its base color texture's place among all textures; 0 is plain white */
    uint32 Texture = 0;

    /** True when it casts shadows from the sun */
    bool bCastShadows = true;
};

// A 3D scene drawn under the 2D drawing of a pass
struct FDrawScene final
{
    /** How it is seen and lit */
    FSceneView View;

    /** World to clip space */
    FMatrix44 ViewProjection;

    /** The part of the target it covers, in pixels */
    FVector2 ViewportPosition;
    FVector2 ViewportSize;

    /** Seconds since the last frame, for automatic exposure */
    float DeltaTime = 0.0f;

    /** The meshes */
    TArray<FDrawMesh> Meshes;

    /** The pixel, from the top-left corner of the viewport, whose light is read back after drawing; unset for none */
    TOptional<FVector2> ProbePixel;
};

// Drawing into one target, in order
struct FDrawPass final
{
    /** The image drawn into; null for the frame */
    struct FVulkanImage* Target = nullptr;

    /** The color the target is first filled with; unset keeps what it holds */
    TOptional<FColor> Clear;

    /** The 3D scene drawn first, if any */
    TOptional<FDrawScene> Scene;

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
