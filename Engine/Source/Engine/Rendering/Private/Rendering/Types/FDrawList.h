#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FLinearColor.h"
#include "Core/Math/Types/FMatrix44.h"
#include "Rendering/Types/FDetailValues.h"
#include "Rendering/Types/FDrawSceneValue.h"
#include "Rendering/Types/FLightGrid.h"
#include "Rendering/Types/FRenderSettings.h"
#include "Rendering/Types/RenderingTypes.h"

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
    uint16 Texture = 0;

    /** The place of the texture that holds its bumps; 0 for a flat one */
    uint16 NormalMap = 0;
};
static_assert(sizeof(FDrawVertex) == 24, "The sprites' shader reads 24 bytes per corner");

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

    /** True to add each triangle's color by its alpha, so overlapping layers add up */
    bool bLayers = false;

    /** True to show the way each surface faces in place of its color */
    bool bNormals = false;

    /** True to add the light of each triangle to what is there, by its alpha */
    bool bAdds = false;

    /** True when something of it has bumps that light shades */
    bool bBumps = false;

    /** True when the lights of its FlatView light it */
    bool bLit = false;

    /** How thick the fog over it is; 0 for none */
    float Fog = 0.0f;

    /** Which of the pass's FlatViews has its light and fog; IndexNone for what shows as it is */
    int32 FlatView = IndexNone;

    /** Which of the list's Tiles it draws in place of triangles; IndexNone for triangles */
    int32 Tiles = IndexNone;

    /** Which of the list's Waters its triangles show; IndexNone for a texture */
    int32 Water = IndexNone;
};

// A square of tiles in view, as the shader of tiles reads it
struct FDrawTileChunk final
{
    /** Where its bottom left is, in cells to the right and up */
    int32 X = 0;
    int32 Y = 0;

    /** Where its cells start among those of all chunks in the list */
    uint32 FirstCell = 0;
    uint32 Unused = 0;
};
static_assert(sizeof(FDrawTileChunk) == 16, "The shader of tiles reads 16 bytes per chunk");

// A grid of tiles as one view sees it
struct FDrawTiles final
{
    /** The bottom left of the cell 0, 0 in clip space without depth, and how one cell to the right and one up move a point there */
    FVector Origin;
    FVector Right;
    FVector Up;

    /** The size of a picture, the way from one to the next, and where the first starts, as shares of the texture */
    FVector2 PictureSize;
    FVector2 Step;
    FVector2 First;

    /** The size of a pixel of the texture, as a share of it */
    FVector2 Pixel;

    /** The texture's place among all textures, and that of the one that holds its bumps; 0 for a flat one */
    uint32 Texture = 0;
    uint32 NormalMap = 0;

    /** How many pictures a row of the texture has, and how many there are */
    uint32 Columns = 1;
    uint32 Count = 0;

    /** Multiplies the texture */
    FColor Tint;

    /** Its run in the list's TileChunks */
    int32 FirstChunk = 0;
    int32 ChunkCount = 0;
};

// The water that a batch of triangles shows. Of each corner, TextureCoordinate is then its place along the water, the red of Color how steep it
// falls, and Texture with NormalMap the bits of its depth
struct FDrawWater final
{
    /** The color that deep water has, and what the water looks like */
    FLinearColor Color;
    FWaterLook Look;

    /** The time that waves go by, in seconds */
    float Time = 0.0f;

    /** True for water cut through, whose waves are its edge; false for a surface seen from above */
    bool bCut = false;
};

// Post processes that run over all that a pass drew so far, in one part of its target. Without any, that picture is only kept, for the water
// drawn next, which shows it bent
struct FDrawOver final
{
    /** How many of the pass's batches they run over; those after it are drawn on top */
    int32 BatchCount = 0;

    /** The part of the target that they change, in pixels */
    FVector2 ViewportPosition;
    FVector2 ViewportSize;

    /** The post processes, in order */
    TArray<FPostProcessRun> Runs;

    /** Without any: the box of that part that is kept, in its pixels */
    FVector2 Min;
    FVector2 Max;
};

// A light on the plane of a 2D scene, as its shader reads it
struct FDrawFlatLight final
{
    /** Stands in FirstCloseness for a light without shadows */
    static constexpr uint32 NoShadows = 0xFFFFFFFF;

    /** Where it is on the picture, in clip space without depth */
    FVector Clip;

    /** How far it reaches, in centimeters; 0 for the sun, which reaches everything */
    float Range = 0.0f;

    /** Its brightness in candela, or in lux for the sun, times its color and the exposure */
    FVector Intensity;

    /** How far in front of the plane it hangs, in centimeters. For the fog, over how much height it thins to about a third */
    float Height = 50.0f;

    /** The way it shines: right and up on the plane, then off it. For the sun the way to it: right and down on the picture */
    FVector Direction;

    /** How far off the plane its cone starts */
    float Depth = 0.0f;

    /** The cosines of the angles from its axis inside which it shines fully, and where its light ends */
    float CosInner = -1.0f;
    float CosOuter = -2.0f;

    /** How wide it is, in centimeters */
    float Size = 0.0f;

    /** Where in the FlatCloseness of the list its own start */
    uint32 FirstCloseness = NoShadows;
};
static_assert(sizeof(FDrawFlatLight) == 64, "The shader of 2D lights reads 64 bytes per light");

// The light on the plane of a 2D scene as one view sees it
struct FDrawFlatView final
{
    /** The size of the view, in pixels */
    FVector2 Size;

    /** The light that falls everywhere from all sides, and that of the sun, both times the exposure */
    FLinearColor Even;
    FLinearColor Sun;

    /** How one centimeter to the right and one up on the plane move a point in clip space without depth */
    FVector Right;
    FVector Up;

    /** Its run in the list's FlatLights. Two more follow it: the sun, for a view with bumps, and the heights of the fog */
    int32 FirstLight = 0;
    int32 LightCount = 0;

    /** The color of its fog. When it glows, the light at each place still multiplies it */
    FVector FogColor;
    bool bFogGlows = false;

    /** True when the fog gets thinner toward the top of the picture */
    bool bFogThins = false;
};

// A line, point or billboard in a 3D scene, as the shapes shader reads it
struct FDrawShape final
{
    /** Where it is, relative to the eye */
    FVector From;

    /** The width of a line or an arrow, or a point's side, in pixels, or a billboard's side in centimeters */
    float Size = 1.0f;

    /** The end of a line or an arrow, relative to the eye */
    FVector To;

    /** Its color, eight bits per channel, red lowest */
    uint32 Color = 0xFFFFFFFF;

    /** What it is */
    EShapeType Type = EShapeType::Line;

    /** A billboard's texture; 0 for plain white */
    uint32 Texture = 0;

    /** 1 to draw it over the scene's surfaces */
    uint32 OnTop = 0;

    /** An arrow's head: how long and wide it is and how round its corners are, as many times the width of its line */
    float HeadLength = 0.0f;
    float HeadWidth = 0.0f;
    float HeadRound = 0.0f;
    uint32 Unused[2] = {};
};
static_assert(sizeof(FDrawShape) == 64, "The shapes shader reads 64 bytes per shape");

// How the particles of one emitter look, as their shader reads it
struct FDrawParticleGroup final
{
    /** What Looks holds: lit by the scene, added to what is behind, pictures that blend into the next, and a way of its own that each faces */
    static constexpr uint32 Lit = 1;
    static constexpr uint32 Added = 2;
    static constexpr uint32 Blended = 4;
    static constexpr uint32 Facing = 8;

    /** The same for bands from one particle to another */
    static constexpr uint32 Ribbon = 16;

    /** The texture, 0 for a soft round dot, and how many pictures it has across and down */
    uint32 Texture = 0;
    uint32 Columns = 1;
    uint32 Rows = 1;
    uint32 Looks = 0;

    /** The width for each centimeter of height, the brightness of its own light, and how far it fades into surfaces */
    float Aspect = 1.0f;
    float Brightness = 1.0f;
    float Softness = 0.0f;

    /** How far into a surface they still show, and how close to the eye they are left out */
    float Lift = 0.0f;
    float Nearest = 0.0f;
};
static_assert(sizeof(FDrawParticleGroup) == 36, "The particles' shader reads 36 bytes per emitter");

// A point or spot light, as the mesh shader reads it
struct FDrawLight final
{
    /** Where it is relative to the eye, in centimeters */
    FVector Position;

    /** How far it reaches, in centimeters */
    float Range = 0.0f;

    /** The direction it shines along */
    FVector Direction = FVector(1.0f, 0.0f, 0.0f);

    /** The cosine of the angle from its axis where its light ends; below -1 for a point light */
    float CosOuter = -2.0f;

    /** Its brightness along its axis in candela, times its color: red, green and blue */
    FVector Intensity;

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

    /** The settings, as they were when the scene was drawn */
    FRenderSettings Settings;

    /** Which start of the views this is; a view that keeps something of another one forgets it */
    uint32 ViewStart = 0;

    /** What each of the detail rules gives in this view, by their number */
    TArray<FDetailValues> Detail;

    /** The meshes, kept from frame to frame */
    class MInstanceScene* Instances = nullptr;

    /** The values that its materials read, by the places of MSceneValuePlaces; made once submitted */
    TArray<FDrawSceneValue> Values;

    /** The point and spot lights; once submitted, only those reaching the view, nearest first */
    TArray<FDrawLight> Lights;

    /** Which of those lights reach each part of the view; made once submitted */
    FLightGrid LightGrid;

    /** The places among all textures of those of the view's particles, in their order; 0 for a soft round dot */
    TArray<uint32> ParticleTextures;

    /** The lines, points and billboards over the scene */
    TArray<FDrawShape> Shapes;

    /** The meshes outlined over the scene; empty for none, which skips the outline's passes */
    FRenderOutline Outline;

    /** The grid over the scene; unset for none, which costs nothing */
    TOptional<FRenderGrid> Grid;

    /** What is drawn of the wind over the ground; empty for nothing */
    FRenderWindView WindView;

    /** The pixel, from the top-left of the viewport, whose light is read back */
    TOptional<FVector2> ProbePixel;

    /** The number the reading at ProbePixel carries back */
    uint32 ProbeRequest = 0;

    /** The color behind the scene, which the pixel at ProbePixel shows where the scene has nothing */
    FColor ProbeBackground;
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

    /** The lights of 2D scenes that Batches name */
    TArray<FDrawFlatView> FlatViews;

    /** The triangles, in order */
    TArray<FDrawBatch> Batches;

    /** The post processes over them, in order */
    TArray<FDrawOver> Overs;
};

// Everything drawn in a frame, before the GPU sees it
struct FDrawList final
{
    /** The corners of every triangle */
    TArray<FDrawVertex> Vertices;

    /** Three per triangle, each naming a vertex */
    TArray<uint32> Indices;

    /** The lights of the 2D scenes in view, and how close what stops those with shadows is in each way */
    TArray<FDrawFlatLight> FlatLights;
    TArray<float> FlatCloseness;

    /** The grids of tiles, their chunks in view, and the cells of those */
    TArray<FDrawTiles> Tiles;
    TArray<FDrawTileChunk> TileChunks;
    TArray<TSharedPtr<const TArray<uint32>>> TileCells;

    /** What the triangles of water look like */
    TArray<FDrawWater> Waters;

    /** The passes, in order */
    TArray<FDrawPass> Passes;
};
