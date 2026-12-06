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

    /** True to add each triangle's color, by its alpha, instead of drawing over, so overlapping layers add up */
    bool bLayers = false;
};

// One level of detail of one run of a mesh's triangles
struct FDrawLod final
{
    /** Its indices, where they start in the mesh's page */
    uint32 FirstIndex = 0;
    uint32 IndexCount = 0;

    /** How far its surface strays from the full run's at most, in centimeters of the mesh's own space */
    float Error = 0.0f;
};

// One run of a mesh's triangles, placed in the world
struct FDrawMesh final
{
    /** The mesh page that holds the mesh, and where the mesh's vertices start in it */
    int32 Page = 0;
    int32 VertexOffset = 0;

    /** The run's indices, where they start in the page */
    uint32 FirstIndex = 0;
    uint32 IndexCount = 0;

    /** The run's levels of detail among the scene's, the full one first, and how many it has; 1 for the full run alone */
    int32 FirstLod = 0;
    int32 LodCount = 1;

    /** Mesh to world space, relative to the eye */
    FMatrix44 World;

    /** The sphere around the mesh, in its own space */
    FVector BoundsCenter;
    float BoundsRadius = 0.0f;

    /** Its material's slot in the material buffer */
    uint32 Material = 0;

    /** Which cell of its material's numbered images it shows, counted across then down */
    uint32 Cell = 0;

    /** Multiplies its material's base color; only red, green and blue count */
    FLinearColor Tint{1.0f, 1.0f, 1.0f, 1.0f};

    /** Multiplies the light its material gives off */
    float EmissiveScale = 1.0f;

    /** Which mesh run this is and where it is in the world, from the exact bits of its world transform, so it does not change when only the eye moves */
    uint64 ShadowHash = 0;

    /** True when it casts shadows from the sun */
    bool bCastShadows = true;

    /** True when it moved this step */
    bool bMoved = false;

    /** The number its caller gave it, which lasts from frame to frame and colors it in the Instances view */
    uint32 Id = 0;
    /** How it is drawn, as State* bits; runs of the same state share a pipeline and face setting */
    uint8 State = StateTwoSided;

    /** The most levels of detail a run has, the full one included */
    static constexpr int32 MaxLods = 8;

    /** A State bit: its material cuts out pixels below an alpha cutoff */
    static constexpr uint8 StateMasked = 1;

    /** A State bit: its material shows both sides of each triangle */
    static constexpr uint8 StateTwoSided = 2;

    /** A State bit: its transform mirrors it, which turns its triangles' winding around */
    static constexpr uint8 StateMirrored = 4;
};

// A line, point or billboard in a 3D scene, as the shapes shader reads it
struct FDrawShape final
{
    /** Where it is, relative to the eye */
    float From[3] = {};

    /** A line's width or a point's side in pixels, or a billboard's side in centimeters */
    float Size = 1.0f;

    /** A line's end, relative to the eye */
    float To[3] = {};

    /** Its color, eight bits per channel, red lowest */
    uint32 Color = 0xFFFFFFFF;

    /** What it is */
    EShapeKind Kind = EShapeKind::Line;

    /** A billboard's texture; 0 for plain white */
    uint32 Texture = 0;

    /** 1 to draw it over the scene's surfaces */
    uint32 OnTop = 0;
    uint32 Unused = 0;
};
static_assert(sizeof(FDrawShape) == 48, "The shapes shader reads 48 bytes per shape");

// A point or spot light, as the mesh shader reads it
struct FDrawLight final
{
    /** Where it is relative to the eye, in centimeters */
    float Position[3] = {};

    /** How far it reaches, in centimeters */
    float Range = 0.0f;

    /** The direction it shines along */
    float Direction[3] = {1.0f, 0.0f, 0.0f};

    /** The cosine of the angle from its axis where its light ends, always below the inner one; below -1 for a point light */
    float CosOuter = -2.0f;

    /** Its brightness along its axis in candela, times its color */
    float Intensity[3] = {};

    /** The cosine of the angle from its axis inside which it shines fully */
    float CosInner = -1.0f;
};
static_assert(sizeof(FDrawLight) == 48, "The mesh shader reads 48 bytes per light");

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

    /** Seconds since the last frame, for automatic exposure and the shadow cache */
    float DeltaTime = 0.0f;

    /** True when the farthest shadow cascade may be kept over frames */
    bool bShadowCache = true;

    /** The most pixels a simpler level of detail may stray from the full mesh on screen; 0 draws only full meshes */
    float LodError = 1.0f;

    /** The meshes */
    TArray<FDrawMesh> Meshes;

    /** The levels of detail of the meshes' runs, each mesh's once */
    TArray<FDrawLod> Lods;

    /** The point and spot lights; once submitted, only those that reach into the view, nearest first, at most the budget */
    TArray<FDrawLight> Lights;

    /** The lines, points and billboards over the scene */
    TArray<FDrawShape> Shapes;

    /** The pixel, from the top-left corner of the viewport, whose light is read back after drawing; unset for none */
    TOptional<FVector2> ProbePixel;

    /** The number the reading at ProbePixel carries back */
    uint32 ProbeRequest = 0;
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
