#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FLightGrid.h"

#include <cstddef>
#include <volk.h>

// The structs the 3D scene's shaders read and write, field for field

/** The most views culling sees: the camera and each level of shadow pages */
inline constexpr int32 MaxCullViews = 1 + LShadowPagesLibrary::MaxLevels;

/** The most levels a depth pyramid has: enough for views 65536 pixels across */
inline constexpr uint32 MaxPyramidLevels = 16;

// One level of shadow pages as the shaders read it
struct FShadowLevelConstants final
{
    /** Where the eye lies inside its page, now and last frame */
    FVector2 EyePlace;
    FVector2 LastEyePlace;

    /** The page the eye is in, now and last frame */
    int32 EyePage[2] = {};
    int32 LastEyePage[2] = {};

    /** Centimeters across one texel, and across the inside of one page */
    float TexelSize = 0.0f;
    float PageSize = 0.0f;
};
static_assert(sizeof(FShadowLevelConstants) == 40, "The shaders read 40 bytes per level of shadow pages");

// One page of the pool; the GPU alone writes it
struct FShadowPageRecord final
{
    /** 1 plus its place in the table, how long the camera has not seen it, and how far from the eye it is */
    uint32 Owner = 0;
    uint32 Age = 0;
    int32 FromEye[2] = {};

    /** Its entry of the table before it is drawn again */
    uint32 Before = 0;
};

// What the update of the shadow pages counts; the GPU alone writes it
struct FShadowPageCounts final
{
    /** The pages to draw again, those asked for and given, and those the camera sees */
    uint32 Redrawn = 0;
    uint32 Asked = 0;
    uint32 Given = 0;
    uint32 Wanted = 0;

    /** Pages by age, and where each age starts */
    uint32 Ages[8] = {};
    uint32 AgePlaces[8] = {};

    /** By level: what is asked, where it starts and what is drawn; then the levels drawn and how many they are */
    uint32 LevelAsks[16] = {};
    uint32 LevelPlaces[16] = {};
    uint32 LevelDrawn[16] = {};
    uint32 DrawnLevels[16] = {};
    uint32 DrawnLevelCount = 0;

    /** By level: the blocks that cannot wait for a tile, and how many of them had their turn */
    uint32 LevelBlocks[16] = {};
    uint32 LevelTiles[16] = {};
};

// What the shadow pages keep between frames; the GPU alone writes it
struct FShadowPageState final
{
    /** By how many levels all shadows are coarser, now and next frame */
    float Bias = 0.0f;
    float NextBias = 0.0f;

    /** The most pages drawn in a frame, and how many the last one drew */
    uint32 Budget = 0;
    uint32 Drawn = 0;

    /** How many tiles the last frame asked for, and how many of them could not wait */
    uint32 Tiles = 0;
    uint32 UrgentTiles = 0;

    /** For how many frames in a row there were too few for those */
    uint32 ShortFrames = 0;
};

// How many casters' instances the shadow pages of a frame need, and whether some did not fit
struct FShadowInstanceCount final
{
    uint32 Used = 0;
    uint32 Dropped = 0;
};

// One caster in one block of shadow pages: the block's number, and in the high half its tile
struct FShadowInstance final
{
    uint32 Section = 0;
    uint32 Block = 0;
};

// The sun's shadow map of a view as the shaders read it
struct FShadowPageConstants final
{
    /** The axes of the map, how many levels and pages it has, and its texture */
    FVector Right;
    uint32 LevelCount = 0;
    FVector Down;
    uint32 PageCount = 0;
    FVector Along;
    uint32 Map = 0;

    /** One texel as a share of the pool */
    FVector2 PoolTexel;

    /** How depth is told, as LShadowPagesLibrary::FDepthCell */
    float DepthPerCentimeter = 0.0f;
    int32 DepthCell = 0;
    float DepthCellSize = 0.0f;
    float EyeDepth = 0.0f;

    /** How wide a shadow's texels may be: at any distance, and on top for each centimeter of it */
    float DetailBase = 0.0f;
    float DetailPerDistance = 0.0f;

    /** The texture that holds the tiles, how many there are, and one of its texels as a share of it */
    uint32 Tiles = 0;
    uint32 TileCount = 0;
    FVector2 TilesTexel;

    /** Where the parts of the pages' memory are */
    VkDeviceAddress Table = 0;
    VkDeviceAddress Marks = 0;
    VkDeviceAddress Pages = 0;
    VkDeviceAddress Rows = 0;
    VkDeviceAddress ChangedRows = 0;
    VkDeviceAddress SwayingRows = 0;
    VkDeviceAddress WaitingRows = 0;
    VkDeviceAddress Blocks = 0;
    VkDeviceAddress Asking = 0;
    VkDeviceAddress Offered = 0;
    VkDeviceAddress Drawn = 0;
    VkDeviceAddress Counts = 0;
    VkDeviceAddress State = 0;
    VkDeviceAddress InstanceCount = 0;

    /** The levels, the sharpest first */
    FShadowLevelConstants Levels[LShadowPagesLibrary::MaxLevels];
};

// What the update of the shadow pages starts and draws, as the GPU reads it
struct FShadowArgs final
{
    /** The groups that give pages */
    uint32 GiveGroups[3] = {};
    uint32 Unused = 0;

    /** The groups that cull the casters */
    uint32 CullGroups[3] = {};

    /** The draw that copies the pages out of their tiles */
    uint32 CopyCorners = 0;
    uint32 CopyPages = 0;
    uint32 CopyFirstCorner = 0;
    uint32 CopyFirstPage = 0;
};

// What the update of the shadow pages gets
struct FShadowUpdateConstants final
{
    /** Where FShadowPageConstants, FShadowArgs and the changed casters' spheres are, and how many spheres, or primitives for
     * what sways */
    VkDeviceAddress Pages = 0;
    VkDeviceAddress Args = 0;
    VkDeviceAddress Changed = 0;
    uint32 ChangedCount = 0;

    /** How many group records culling looks at, free ones too */
    uint32 GroupCount = 0;

    /** The eye, relative to the world's origin */
    FVector Eye;

    /** 1 when the light turned */
    uint32 Turned = 0;

    /** Where culling counts, or zero */
    VkDeviceAddress Totals = 0;

    /** Where the primitives are, the FGpuMovement of each, and what the shadows of each kind get, as FGpuDetailRule */
    VkDeviceAddress Primitives = 0;
    VkDeviceAddress Movements = 0;
    VkDeviceAddress Rules = 0;

    /** The number of the frame, and which blocks get their tiles, as a bit of theirs */
    uint32 Frame = 0;
    uint32 Asking = 0;
};

// What the marking of the shadow pages gets
struct FShadowMarkConstants final
{
    /** Where FShadowPageConstants is */
    VkDeviceAddress Pages = 0;

    /** The depth image, and which pixel of each square of Step pixels is looked at */
    uint32 Depth = 0;
    uint32 Step = 1;
    uint32 Offset[2] = {};

    /** The view's size, and how many threads look past each edge */
    VkExtent2D Size = VkExtent2D();
    uint32 Margin[2] = {};
    uint32 Unused[2] = {};

    /** Which way the eye looks, and half the picture one centimeter away */
    FVector Forward;
    float NearClip = 0.0f;
    FVector Right;

    /** How far shadows reach, in centimeters */
    float Distance = 0.0f;
    FVector Up;

    /** For a view without perspective, half of how deep it reaches; else 0 */
    float OrthographicDepth = 0.0f;
};

// The clouds of a view as the shaders read them, in kilometers
struct FCloudConstants final
{
    /** Toward the light that the clouds get, and 1 when that is the moon's */
    FVector Sun = FVector(0.0f, 0.0f, 1.0f);
    uint32 Moonlight = 0;

    /** That light on the ground at noon, in lux, and the share of sky the clouds cover */
    FVector SunLight;
    float Coverage = 0.0f;

    /** Where the eye is over the images of the noise, and where the middle of the shadow's image is */
    FVector2 Place;
    FVector2 ShadowMiddle;

    /** How high above the ground the layer starts and how high it is */
    float Bottom = 0.0f;
    float Thickness = 1.0f;
    float Density = 1.0f;
    float Size = 1.0f;

    /** The ray's sideways lean per 1 of rise, and the eye's height above ground */
    FVector2 Lean;
    float EyeHeight = 0.0f;
    float MeanLight = 1.0f;

    /** The images of the noise, and of the light that comes through the layer; 0 for no shadow */
    uint32 Weather = 0;
    uint32 Shape = 0;
    uint32 Detail = 0;
    uint32 Shadow = 0;

    /** The view's clouds, 0 for none, the ground-light table, and the shadow image weight */
    uint32 Image = 0;
    uint32 GroundLight = 0;
    float ShadowShare = 0.0f;
    uint32 Unused0 = 0;

    /** Where the eye is over the image of the regions, from 0 to 1 */
    FVector2 Region;
    uint32 Unused1 = 0;
    uint32 Unused2 = 0;
};
static_assert(sizeof(FCloudConstants) == 128, "The shaders read 128 bytes of clouds");

// The grid of a view's lights as the shaders read it
struct FLightGridConstants final
{
    /** The rows X, Y and W of the matrix from eye-relative world space to clip space */
    float ClipX[4] = {};
    float ClipY[4] = {};
    float ClipW[4] = {};

    /** Which way the eye looks; the slice of a depth is SliceOffset plus SliceScale times it */
    FVector Forward;
    float SliceScale = 0.0f;
    float SliceOffset = 0.0f;

    /** 1 when the slices follow the log2 of the depth */
    uint32 LogSlices = 0;

    /** How many lights the view has; with none the addresses below are 0 */
    uint32 LightCount = 0;

    /** The most lights one cell names, and how many cells there are */
    uint32 MaxCellLights = FLightGrid::MaxCellLights;
    uint32 Columns = FLightGrid::Columns;
    uint32 Rows = FLightGrid::Rows;
    uint32 Slices = FLightGrid::Slices;

    /** Nothing before this slice is lit */
    float LowestSlice = 0.0f;

    /** Where the lights are, nearest the eye first, then the cells, then the lights that each cell names */
    VkDeviceAddress Lights = 0;
    VkDeviceAddress Cells = 0;
    VkDeviceAddress Names = 0;
    uint32 Unused0[2] = {};
};
static_assert(sizeof(FLightGridConstants) == 128, "The shaders read 128 bytes of light grid");

// The scene's constants as the mesh shader reads them
struct FSceneConstants final
{
    /** World to clip space */
    FMatrix44 ViewProjection;

    /** The eye, then the sun's direction and the sun's light, opacity unused */
    FVector Eye;
    float Unused0 = 0.0f;
    FVector SunDirection;
    float Unused1 = 0.0f;
    FLinearColor SunLight;

    /** The light from all around in nits: sky above the horizon, ground below; opacity unused */
    FLinearColor AmbientSky;
    FLinearColor AmbientGround;

    /** Which way the eye looks */
    FVector ViewForward;
    uint32 Unused5 = 0;

    /** How far shadows reach in centimeters, and the biases in texels */
    float ShadowDistance = 0.0f;
    float DepthBias = 0.0f;
    float NormalBias = 0.0f;

    /** 1 for a view without perspective */
    uint32 Orthographic = 0;

    /** The debug color, numbered as EViewColor */
    uint32 ViewColor = 0;
    uint32 Unused6 = 0;

    /** Where FShadowPageConstants is, or zero for no shadows */
    VkDeviceAddress Shadows = 0;

    /** The colors the debug entry point draws with, in display space */
    FLinearColor Ramp[8];

    /** The point and spot lights, and which of them reach each part of the view */
    FLightGridConstants LightGrid;

    /** Direction of the sky's sun, and the brightness of the stars and Milky Way */
    FVector SkySunDirection;
    float StarBrightness = 0.0f;
    FVector SkySunLight;
    float MilkyWayBrightness = 0.0f;

    /** The axes of the galaxy in the world, and the picture of the Milky Way; 0 for none */
    FVector GalaxyX;
    uint32 MilkyWay = 0;
    FVector GalaxyY;
    uint32 Unused7 = 0;
    FVector GalaxyZ;
    uint32 Unused8 = 0;

    /** Toward the moon, and half its width in radians; 0 for no moon */
    FVector MoonDirection;
    float MoonRadius = 0.0f;

    /** The moon's right side and its north, as the eye sees them */
    FVector MoonRight;
    uint32 Unused9 = 0;
    FVector MoonUp;
    uint32 Unused10 = 0;
    FVector MoonLight;
    uint32 Unused11 = 0;

    /** The glow of the air by the moon and the stars, in nits, which the sky light's shader writes */
    FVector NightAir;
    uint32 Unused12 = 0;

    /** The clouds */
    FCloudConstants Clouds;

    /** World to clip space last frame, seen from last frame's eye, and how far the eye moved since */
    FMatrix44 LastViewProjection;
    FVector EyeMoved;
    uint32 Unused13 = 0;

    /** The picture's size, and how far this frame draws the scene to the right and down, in pixels */
    FVector2 PictureSize;
    FVector2 Shift;

    /** The images of the light and the depth behind see-through surfaces; 0 when the view has no water */
    uint32 BehindLight = 0;
    uint32 BehindDepth = 0;

    /** The nearest distance seen, in centimeters, and the time in seconds that waves go by */
    float NearClip = 0.0f;
    float Time = 0.0f;

    /** The view of the sky, 0 without a sky, and where the eye is over the planet, in kilometers */
    uint32 SkyView = 0;
    float SkyHeight = 0.0f;
    float SkyRadius = 0.0f;

    /** How high the eye is above the thickest fog, in centimeters */
    float FogAbove = 0.0f;

    /** The share of light that fog sends on per color, and its loss per centimeter at its thickest; 0 for no fog */
    FVector FogColor;
    float FogLoss = 0.0f;

    /** The height that fog thins over, in centimeters */
    float FogHeight = 1.0f;

    /** The image of the depth of the water alone; 0 when the view does not have both water and glass */
    uint32 WaterDepth = 0;

    /** Where FWindConstants is; zero when nothing sways */
    VkDeviceAddress Wind = 0;

    /** Where the scene values are that materials read, as FDrawSceneValue */
    VkDeviceAddress Values = 0;

    /** Where the group of each section is, as uint32; zero but in the view of the scene's groups */
    VkDeviceAddress SectionGroups = 0;
};
static_assert(sizeof(FSceneConstants) == 912, "The mesh shader reads 912 bytes of scene constants");

// A ball of moving air, as the shaders read it
struct FWindSource final
{
    /** Its middle, how far it reaches, the arrow that it blows along or around, and the most that it moves the air */
    FVector Place;
    float Radius = 1.0f;
    FVector Direction;
    float Speed = 0.0f;

    /** Which way the air moves, numbered as EWindFlow */
    uint32 Flow = 0;
    uint32 Unused[3] = {};
};

// The wind at one moment, as the shaders read it
struct FWindState final
{
    /** The way it blows, how far it blew, and how far the world's origin moved */
    FVector2 Direction;
    FVector2 Drift;
    FVector2 Origin;

    /** Its speed, how much of it comes and goes, how large a gust is, and the seconds that swings go by */
    float Speed = 0.0f;
    float Gusts = 0.0f;
    float GustSize = 1.0f;
    float Time = 0.0f;

    /** How far the world's origin moved up */
    float OriginHeight = 0.0f;

    /** How many sources there are, and where */
    uint32 SourceCount = 0;
    VkDeviceAddress Sources = 0;

    /** Where the map of what is pushed aside is, zero for none, its first cell, how many cells it has along each side, and how
     * large one is, in centimeters */
    VkDeviceAddress Pushes = 0;
    int32 FirstPush[2] = {};
    int32 PushCells = 0;
    float PushCellSize = 1.0f;

    /** Where the grids are of what solid things change of the wind, in the last two steps of the air, zero for none, and how far it is
     * from the first to the second */
    VkDeviceAddress Grids[2] = {};
    float GridShare = 1.0f;
    float Unused = 0.0f;
};

// What a grid of the changed wind starts with on the GPU. The heights of the ground and the cells follow
struct FWindGridHead final
{
    /** The first cell along X and Y, the most that a cell changes of the wind, and how many floors there are */
    int32 First[2] = {};
    float Most = 0.0f;
    int32 Floors = 0;
};

// What the shader that makes the map of what is pushed aside reads
struct FPushConstants final
{
    /** Where the pushers are, the map of the frame before, zero for none, and the one to make */
    VkDeviceAddress Pushers = 0;
    VkDeviceAddress Last = 0;
    VkDeviceAddress Now = 0;

    /** The first cell of each map */
    int32 LastFirst[2] = {};
    int32 First[2] = {};

    /** How many pushers there are, and how much is left of what was pushed in the frame before */
    uint32 PusherCount = 0;
    float Kept = 0.0f;

    /** How many cells the maps have along each side, and how large one is, in centimeters */
    int32 Cells = 0;
    float CellSize = 1.0f;
};

// All that the passes of one view know of the wind
struct FWindConstants final
{
    /** The wind now, and when the view was last drawn */
    FWindState Now;
    FWindState Last;

    /** Where it is how each batch sways, as FGpuSway, each way to sway, as FGpuSwayKind, and the FGpuSwayForce of each primitive */
    VkDeviceAddress Sways = 0;
    VkDeviceAddress Kinds = 0;
    VkDeviceAddress Forces = 0;
};

// What the shader that finds what moves each placed mesh reads
struct FSwayForceConstants final
{
    /** Where FWindConstants and the primitives are */
    VkDeviceAddress Wind = 0;
    VkDeviceAddress Primitives = 0;

    /** Where it writes the FGpuSwayForce and the FGpuMovement of each primitive */
    VkDeviceAddress Forces = 0;
    VkDeviceAddress Movements = 0;

    /** How many primitive records there are, free ones too */
    uint32 Count = 0;

    /** The seconds since the view was last drawn, and 1 when the wind changed otherwise than with time */
    float Passed = 0.0f;
    uint32 Jumped = 0;
    uint32 Unused = 0;
};

// What the mesh shader gets
struct FMeshConstants final
{
    /** Where the scene's constants, exposure, primitives, sections and lists are */
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Exposure = 0;
    VkDeviceAddress Primitives = 0;
    VkDeviceAddress Sections = 0;
    VkDeviceAddress Visible = 0;

    /** Where every mesh's materials are */
    VkDeviceAddress Materials = 0;

    /** The eye, relative to the world's origin, and the frame's number */
    FVector Eye;
    uint32 Frame = 0;

    /** 2 while drawing what occlusion culling's second pass found, else 0 or 1 */
    uint32 Pass = 0;

    /** The visibility buffer's place among the textures, for the pass that works out the light */
    uint32 Shown = 0;

    /** Where each batch's FBatchDraw is */
    VkDeviceAddress Batches = 0;

    /** Where FClusterWork is, which the debug views read; zero when no mesh is drawn in clusters */
    VkDeviceAddress Clusters = 0;

    /** Where the primitives sent this frame are as they were before it */
    VkDeviceAddress LastPrimitives = 0;

    /** Where each batch's FMeshSource is */
    VkDeviceAddress Sources = 0;

    /** Where the FGraphPixels is, and the graph whose shader runs; zero for a view without materials made of nodes */
    VkDeviceAddress Graphs = 0;
    uint32 Graph = 0;

    /** 1 while only the glass is drawn that lies behind water, which comes over it */
    uint32 BehindWater = 0;
};

// Which pixels show materials made of nodes, by the material's shader. Each pixel's place and then its light follow it in memory
struct FGraphPixels final
{
    /** The most shaders of graphs at once; 0 stands for a material without a graph */
    static constexpr uint32 MaxGraphs = 256;

    /** Where the groups of threads are that each shader runs: four numbers each */
    VkDeviceAddress Dispatches = 0;

    /** By shader: how many pixels show it, where the first is, and where the last one placed ends */
    uint32 Counts[MaxGraphs] = {};
    uint32 Firsts[MaxGraphs] = {};
    uint32 Ends[MaxGraphs] = {};
};

// What the shader that moves the corners of a mesh into a pose gets
struct FPosingConstants final
{
    /** The bones and weights of the mesh's corners, and the corners at rest */
    VkDeviceAddress Weights = 0;
    VkDeviceAddress RestPositions = 0;
    VkDeviceAddress RestAttributes = 0;

    /** Three rows for each bone */
    VkDeviceAddress Bones = 0;

    /** Where the moved corners go, and where they were in the frame before */
    VkDeviceAddress Positions = 0;
    VkDeviceAddress Attributes = 0;
    VkDeviceAddress LastPositions = 0;

    /** How many corners there are */
    uint32 CornerCount = 0;

    /** How many of them have a place in Before */
    uint32 BeforeCount = 0;

    /** Where the corners are when no bones move them, as FPosedCorner each; zero for bones */
    VkDeviceAddress Given = 0;

    /** Where the first corners were placed in the frame before: in Positions, or in those of a copy with more or fewer corners */
    VkDeviceAddress Before = 0;
};

// Where one batch's triangles are in GPU memory, for the shaders that find a triangle by its number
struct FMeshSource final
{
    /** Its page's indices */
    VkDeviceAddress Indices = 0;

    /** The positions and the other attributes of its mesh's first vertex, with the rest after them */
    VkDeviceAddress Positions = 0;
    VkDeviceAddress Attributes = 0;

    /** The same positions in the frame before; zero for a mesh that follows no pose */
    VkDeviceAddress LastPositions = 0;

    /** Its first index in the page */
    uint32 FirstIndex = 0;

    /** 1 when its material shows both sides of each triangle */
    uint32 TwoSided = 0;

    /** Its mesh's first vertex in the page */
    uint32 FirstVertex = 0;
    uint32 Unused = 0;
};

// What the shadow shader gets
struct FShadowConstants final
{
    /** The eye, relative to the world's origin, and the seconds that the world has run */
    FVector Eye;
    float Time = 0.0f;

    /** Where the primitives, the sections, the casters of each tile, the materials and the pages are */
    VkDeviceAddress Primitives = 0;
    VkDeviceAddress Sections = 0;
    VkDeviceAddress Instances = 0;
    VkDeviceAddress Materials = 0;
    VkDeviceAddress Pages = 0;

    /** Where FWindConstants is; zero when nothing sways */
    VkDeviceAddress Wind = 0;

    /** Where the scene values are that materials read, as FDrawSceneValue */
    VkDeviceAddress Values = 0;
};

// What one kind of placed mesh gets in one view, as the shaders read it: FDetailValues in pixels of the view
struct FGpuDetailRule final
{
    /** How far it may stray, and the least radius that it is still drawn with */
    float Error = 1.0f;
    float LeastSize = 0.0f;

    /** How far it moves before its shadow is drawn again, and 1 when that waits for its turn after what the GPU moved */
    float Motion = 0.0f;
    uint32 TakesTurns = 0;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FGpuDetailRule&) const = default;
};

// One view as the culling shader reads it
struct FCullView final
{
    /** Its planes, pointing in */
    TStaticArray<FPlane, 12> Planes;

    /** Only primitives whose flags, masked by FlagMask, equal FlagMatch count */
    uint32 FlagMask = 0;

    /** The least size of what it shows, among all kinds, in pixels */
    float LeastSize = 0.0f;

    /** How many centimeters a pixel covers: at any distance, and on top for each centimeter from the eye */
    float PixelBase = 0.0f;
    float PixelPerDistance = 0.0f;

    /** How many of Planes it tests */
    uint32 PlaneCount = 0;

    /** The flags FlagMask must leave */
    uint32 FlagMatch = 0;

    /** 1 plus the level of shadow pages it draws; 0 for the camera */
    uint32 ShadowLevel = 0;

    uint32 Unused = 0;

    /** With W 1 where it looks from, relative to the eye; with W 0 the direction it looks along */
    FVector Viewer;
    float ViewerW = 0.0f;

    /** Where it is what each kind gets in it, as FGpuDetailRule */
    VkDeviceAddress Rules = 0;
};
static_assert(sizeof(FCullView) == 248, "The culling shader reads 248 bytes per view");

// One indirect indexed draw, as the GPU reads it, and the run of draws it is issued in
struct FDrawCommand final
{
    /** The draw, as indirect drawing reads it */
    uint32 IndexCount = 0;
    uint32 InstanceCount = 0;
    uint32 FirstIndex = 0;
    int32 VertexOffset = 0;
    uint32 FirstInstance = 0;

    /** The draw that starts its run, counted within its view */
    uint32 RunStart = 0;

    /** On a run's first draw: how many draws the GPU issues; culling raises it from 0 */
    uint32 DrawCount = 0;

    /** Where the clusters of its run's meshes go, among the cluster bins */
    uint32 Bin = 0;
};
static_assert(sizeof(FDrawCommand) == 32, "The culling shader reads 32 bytes per draw");

// One batch as the culling and mesh shaders read it
struct FBatchDraw final
{
    /** The lowest corner of the box around the mesh's part, in the mesh's own space */
    FVector Corner;

    /** Its draw, counted within a view */
    uint32 Draw = 0;

    /** Where its triangles' clusters are, how many, and what holds for them, as MInstanceScene's cluster flags */
    VkDeviceAddress Clusters = 0;
    uint32 ClusterCount = 0;
    uint32 ClusterFlags = 0;

    /** The most of them that one view can show */
    uint32 MostShown = 0;

    /** How many groups its clusters have, and where the groups and the blocks are */
    uint32 GroupCount = 0;
    VkDeviceAddress Groups = 0;
    VkDeviceAddress Blocks = 0;

    /** The sphere around the spheres of all its groups, in the mesh's own space */
    FVector DetailCenter;
    float DetailRadius = 0.0f;

    /** The error that every view allows it, in the mesh's own centimeters */
    float LeastError = 0.0f;
    uint32 Unused = 0;
};
static_assert(sizeof(FBatchDraw) == 80, "The culling and mesh shaders read 80 bytes per batch");

// What the culling shader gets
struct FCullConstants final
{
    /** Where the primitives, the sections, the draws, the visible lists and the views are */
    VkDeviceAddress Primitives = 0;
    VkDeviceAddress Sections = 0;
    VkDeviceAddress Commands = 0;
    VkDeviceAddress Visible = 0;
    VkDeviceAddress Views = 0;

    /** Where each batch's FBatchDraw is */
    VkDeviceAddress Draws = 0;

    /** Where culling counts what it lets through, as FCullCounts; zero for no count */
    VkDeviceAddress Counts = 0;

    /** How many draws each view has */
    uint32 BatchCount = 0;

    /** 0 culls every view once; 1 and 2 are occlusion culling's two passes */
    uint32 Pass = 0;

    /** The eye, relative to the world's origin */
    FVector Eye;
    uint32 Unused = 0;

    /** Where FGroupWork is */
    VkDeviceAddress Groups = 0;

    /** Where FOcclusion is; zero without occlusion culling */
    VkDeviceAddress Occlusion = 0;

    /** Where FClusterWork is; zero when no mesh is drawn in clusters */
    VkDeviceAddress Clusters = 0;

    /** Where FShadowPageConstants is, or zero without shadows */
    VkDeviceAddress Shadows = 0;

    /** Where the FGpuMovement of each primitive is; zero when the GPU moves nothing */
    VkDeviceAddress Movements = 0;
};

// One group of a scene whose members are to be tested
struct FGroupTask final
{
    uint32 Group = 0;

    /** The views that may show some of them, a bit for each: the first for the camera, then the levels of shadow pages */
    uint32 Views = 0;
};

// The groups that the camera, or the levels of shadow pages, may show
struct FGroupList final
{
    /** Where its tasks are, and the FClusterDispatch that starts a group of threads for each */
    VkDeviceAddress Tasks = 0;
    VkDeviceAddress Dispatch = 0;
};

// What the test of a scene's groups reads and writes
struct FGroupWork final
{
    /** Where the groups are */
    VkDeviceAddress Groups = 0;

    /** Those that pass, for the camera and for all levels of shadow pages */
    FGroupList Camera;
    FGroupList Shadows;

    /** How many group records there are, free ones too */
    uint32 Count = 0;

    /** 1 to pass every group on to the camera, to see what it culls */
    uint32 ShowCulled = 0;
};

// What the shader that tests groups gets
struct FGroupCullConstants final
{
    /** The eye, relative to the world's origin */
    FVector Eye;

    /** 0 culls every view once; 1 and 2 are occlusion culling's two passes */
    uint32 Pass = 0;

    /** Where FGroupWork and the views are */
    VkDeviceAddress Work = 0;
    VkDeviceAddress Views = 0;

    /** Where FOcclusion, FShadowPageConstants and FCullCounts are; zero without occlusion culling, shadows or a count */
    VkDeviceAddress Occlusion = 0;
    VkDeviceAddress Shadows = 0;
    VkDeviceAddress Counts = 0;
};

// What the second pass of occlusion culling tests against
struct FOcclusion final
{
    /** Eye-relative world space to the camera's clip space when the pyramid was drawn */
    FMatrix44 ViewProjection;

    /** The eye the pyramid was drawn from, relative to the world's origin */
    FVector Eye;

    /** How many levels the pyramid has */
    uint32 LevelCount = 0;

    /** The size of the view, in pixels */
    VkExtent2D Size = VkExtent2D();

    /** The view the second pass writes its draws into */
    uint32 SecondView = 0;
    uint32 Unused = 0;

    /** Where each level starts in the pyramid, in floats */
    uint32 LevelStarts[MaxPyramidLevels] = {};

    /** The pyramid, and by primitive whether the camera saw it last frame */
    VkDeviceAddress Pyramid = 0;
    VkDeviceAddress LastSeen = 0;
    VkDeviceAddress Seen = 0;
};

// One cluster of a mesh as the culling shader reads it
struct FGpuCluster final
{
    /** The sphere around it, in the mesh's own space */
    FVector Center;
    float Radius = 0.0f;

    /** The direction its triangles face, and the sine of how far they turn from it; 1 when every way */
    FVector ConeAxis;
    float ConeCutoff = 1.0f;

    /** Its indices in its mesh page */
    uint32 FirstIndex = 0;
    uint32 IndexCount = 0;

    /** Among its section's groups, the one it is a simpler copy of and the one it is in; NoGroup without one */
    uint32 Group = NoGroup;
    uint32 Parent = NoGroup;

    /** The number of no group */
    static constexpr uint32 NoGroup = 0xFFFFFFFFu;
};
static_assert(sizeof(FGpuCluster) == 48, "The culling shader reads 48 bytes per cluster");

// Clusters side by side that simpler ones take the place of, all at once
struct FGpuClusterGroup final
{
    /** The sphere whose distance decides for all of them, in the mesh's own space */
    FVector Center;
    float Radius = 0.0f;

    /** How far their simpler copy strays from the full mesh, in centimeters */
    float Error = 0.0f;

    /** How often the triangles of their simpler copy were made simpler, and from bit 8 on, how many of the clusters before the
     * first of them a view shows at most */
    uint32 LevelAndShown = 0;

    /** The first of them among their section's clusters, and the most error of this group and all after it */
    uint32 FirstCluster = 0;
    float LaterError = 0.0f;
};
static_assert(sizeof(FGpuClusterGroup) == 32, "The culling shader reads 32 bytes per group of clusters");

// Clusters of one section side by side, skipped by one test when none of them can show
struct FGpuClusterBlock final
{
    /** The sphere around its clusters, in the mesh's own space */
    FVector Center;
    float Radius = 0.0f;

    /** The sphere whose distance decides for the levels of its clusters */
    FVector DetailCenter;
    float DetailRadius = 0.0f;

    /** The errors that decide for its clusters' levels, as FMeshClusterBlock has them */
    float MostError = 0.0f;
    float LeastError = 0.0f;
    uint32 Unused[2] = {};
};
static_assert(sizeof(FGpuClusterBlock) == 48, "The culling shader reads 48 bytes per block of clusters");

// Up to ClustersPerTask clusters, or blocks of clusters, of one section for one view to test; the GPU alone writes and reads them
struct FClusterTask final
{
    /** The section, its first cluster or block to test, how many, and the views it is culled for and drawn into */
    uint32 Section = 0;
    uint32 First = 0;
    uint32 Count = 0;
    uint32 Views = 0;
};

// One cluster of a mesh that shows only a few, to test beside those of other meshes; the GPU alone uses them
struct FSingleCluster final
{
    /** The section, and its cluster and views in the bits of one number */
    uint32 Section = 0;
    uint32 Packed = 0;
};

// The clusters that one run of draws of one view shows
struct FClusterBin final
{
    /** Its first draw among the cluster draws, which is its first place too, and for how many of each it has room */
    uint32 First = 0;
    uint32 Capacity = 0;

    /** How many places its meshes asked for, how many draws show its clusters, and how many places those draws use; culling
     * raises them from 0 */
    uint32 Reserved = 0;
    uint32 Count = 0;
    uint32 Placed = 0;
};

// How many groups of a culling shader to start, as indirect dispatch reads it
struct FClusterDispatch final
{
    /** The groups each way, how many tasks they have, and how many all meshes could need for the camera and for shadows,
     * which must fit */
    uint32 GroupsX = 0;
    uint32 GroupsY = 1;
    uint32 GroupsZ = 1;
    uint32 Used = 0;
    uint32 Asked = 0;
    uint32 ShadowAsked = 0;
};

// One indirect indexed draw of one cluster, or of several that follow each other
struct FClusterDraw final
{
    /** The draw, as indirect drawing reads it */
    uint32 IndexCount = 0;
    uint32 InstanceCount = 0;
    uint32 FirstIndex = 0;
    int32 VertexOffset = 0;
    uint32 FirstInstance = 0;
};
static_assert(sizeof(FClusterDraw) == sizeof(VkDrawIndexedIndirectCommand), "Indirect drawing reads cluster draws");

// What one copy of a cluster draw of the camera shows. A pixel knows its copy, but not its draw
struct FClusterPlace final
{
    /** Where its triangles start among the indices */
    uint32 FirstIndex = 0;

    /** How far they may lie from the full mesh, in centimeters of the world */
    float Stray = 0.0f;
};

// What the culling of clusters reads and writes in one frame of one view
struct FClusterWork final
{
    /** Where the tasks that test clusters and those that test blocks are, each with its dispatch */
    VkDeviceAddress Tasks = 0;
    VkDeviceAddress Dispatch = 0;
    VkDeviceAddress BlockTasks = 0;
    VkDeviceAddress BlockDispatch = 0;

    /** Where the single clusters to test are, and their dispatch */
    VkDeviceAddress Singles = 0;
    VkDeviceAddress SingleDispatch = 0;

    /** Where the bins and the cluster draws are, and what each copy of those draws shows */
    VkDeviceAddress Bins = 0;
    VkDeviceAddress Draws = 0;
    VkDeviceAddress Places = 0;

    /** By place, which cluster it shows and why it was culled; zero unless a debug view asks */
    VkDeviceAddress Shown = 0;

    /** Bits of the clusters that the camera saw last frame, and this frame */
    VkDeviceAddress LastSeen = 0;
    VkDeviceAddress Seen = 0;

    /** How many tasks there is room for */
    uint32 TaskCapacity = 0;

    /** Where the clusters' sections start in the list of visible sections */
    uint32 FirstVisible = 0;

    /** 1 to draw the clusters that the camera culls too */
    uint32 ShowCulled = 0;

    /** How many single clusters there is room for */
    uint32 SingleCapacity = 0;

    /** Where the casters of each tile of shadow pages and their count are, and how many there is room for */
    VkDeviceAddress ShadowInstances = 0;
    VkDeviceAddress ShadowInstanceCount = 0;
    uint32 ShadowCapacity = 0;

    /** How many centimeters a pixel of the camera covers: at any distance, and on top for each centimeter of it */
    float PixelBase = 0.0f;
    float PixelPerDistance = 0.0f;

    /** How many of the tasks shadows may take; the others are the camera's */
    uint32 ShadowTaskCapacity = 0;

    /** The bin after those of the runs, where culling writes how many tasks were asked for when they did not fit */
    uint32 LackBin = 0;
};

// What the shaders that cull clusters and blocks of clusters get
struct FClusterCullConstants final
{
    /** Where the primitives, the sections, the draws of whole meshes, the visible lists and the views are */
    VkDeviceAddress Primitives = 0;
    VkDeviceAddress Sections = 0;
    VkDeviceAddress Commands = 0;
    VkDeviceAddress Visible = 0;
    VkDeviceAddress Views = 0;

    /** Where each batch's FBatchDraw is */
    VkDeviceAddress Batches = 0;

    /** Where culling counts, FOcclusion and FClusterWork are; zero for no count and no occlusion */
    VkDeviceAddress Counts = 0;
    VkDeviceAddress Occlusion = 0;
    VkDeviceAddress Work = 0;

    /** 0 culls every view once; 1 and 2 are occlusion culling's two passes */
    uint32 Pass = 0;

    /** How many draws each view has */
    uint32 BatchCount = 0;

    /** The eye, relative to the world's origin */
    FVector Eye;

    /** Where FShadowPageConstants is, or zero without shadows */
    VkDeviceAddress Shadows = 0;

    /** Where the FGpuMovement of each primitive is; zero when the GPU moves nothing */
    VkDeviceAddress Movements = 0;
};

// What the depth pyramid shader gets
struct FHzbConstants final
{
    /** The pyramid, all its levels one after another */
    VkDeviceAddress Pyramid = 0;

    /** The size of what is read, and of the level written */
    VkExtent2D SourceSize = VkExtent2D();
    VkExtent2D TargetSize = VkExtent2D();

    /** Where the level read and the level written start in the pyramid */
    uint32 SourceStart = 0;
    uint32 TargetStart = 0;

    /** The depth image read for the first level, and 1 to read it rather than the level before */
    uint32 DepthTexture = 0;
    uint32 FromDepth = 0;
};

// What culling counts, for Insights
struct FCullCounts final
{
    /** The instances the camera sees */
    uint32 VisibleInstances = 0;

    /** The triangles of what the camera sees, and of what the shadow pages draw */
    uint32 Triangles = 0;
    uint32 ShadowTriangles = 0;

    /** The draws into shadow pages */
    uint32 ShadowDraws = 0;

    /** The sections the first pass did not draw that the depth pyramid hides, and all those of the groups that it hides */
    uint32 Occluded = 0;

    /** The clusters the camera draws, and those the levels of shadow pages draw */
    uint32 Clusters = 0;
    uint32 ShadowClusters = 0;

    /** The camera's clusters that are outside of its view, that face away, and that the pyramid hides */
    uint32 ClustersOutside = 0;
    uint32 ClustersFacingAway = 0;
    uint32 ClustersHidden = 0;

    /** The sections drawn whole because the lists of clusters were full */
    uint32 ClustersFull = 0;

    /** The clusters tested one by one for every view, and the blocks tested before them */
    uint32 ClustersTested = 0;
    uint32 BlocksTested = 0;

    /** The shadow pages drawn, those the camera sees, and those it sees that got no page */
    uint32 ShadowPagesDrawn = 0;
    uint32 ShadowPagesSeen = 0;
    uint32 ShadowPagesMissing = 0;

    /** The tiles that casters were drawn into for them */
    uint32 ShadowTiles = 0;

    /** The groups whose members were tested for the camera, and for the levels of shadow pages */
    uint32 Groups = 0;
    uint32 ShadowGroups = 0;
};

// What the tonemap shader gets
struct FTonemapConstants final
{
    /** Where the exposure is */
    VkDeviceAddress Exposure = 0;

    /** The scene light image's texture index */
    uint32 Texture = 0;

    /** 0 for AgX, 1 for PBR Neutral */
    uint32 Tonemapper = 0;

    /** The bloom image's texture index, 0 for none; how many images were added into it */
    uint32 Bloom = 0;
    uint32 BloomLevels = 0;
    float BloomIntensity = 0.0f;

    /** How the image is shown */
    ETonemapMode Mode = ETonemapMode::Lit;
};

// What every post process reads first: the picture the passes before it made
struct FPostProcessInput final
{
    /** The picture's texture index */
    uint32 Texture = 0;

    /** The frame's number */
    uint32 Frame = 0;

    /** The picture's size, in pixels */
    FVector2 Size;

    /** Where FPostProcessScene is; 0 for a pass that does not read depth */
    VkDeviceAddress Scene = 0;

    /** The shader's own parameters start at a multiple of 16 bytes */
    uint32 Unused[2] = {};
};

// What a post process's shader gets: the input, then its own parameters, as PostProcess.slang lays them out
struct FPostProcessConstants final
{
    /** The picture so far */
    FPostProcessInput Input;

    /** What its Gather filled */
    FPostProcessParameters Parameters;
};
static_assert(offsetof(FPostProcessConstants, Parameters) == sizeof(FPostProcessInput), "The parameters follow the input.");

// What the shapes shader gets
struct FShapeConstants final
{
    /** Eye-relative world space to clip space */
    FMatrix44 ViewProjection;

    /** Which way is right and up for the eye, and how far the depth image is drawn aside, as a share of the picture */
    FVector Right;
    float ShiftX = 0.0f;
    FVector Up;
    float ShiftY = 0.0f;

    /** Where the shapes are */
    VkDeviceAddress Shapes = 0;

    /** The part of the target the scene covers, in pixels */
    FVector2 ViewportPosition;
    FVector2 ViewportSize;

    /** The scene's depth image */
    uint32 DepthTexture = 0;

    /** 1 for a view without perspective */
    uint32 Orthographic = 0;
};
static_assert(sizeof(FShapeConstants) == 128, "The shapes shader reads 128 bytes of push constants");

// The debug shapes that the shaders of a view add in a frame, as DebugDraw.slang and indirect drawing read them
struct FShaderShapes final
{
    /** The draw of all of them: a quad for each. Shaders raise the count from 0 */
    uint32 Corners = 6;
    uint32 Count = 0;
    uint32 FirstCorner = 0;
    uint32 FirstShape = 0;

    /** Where they are, as FDrawShape, and how many there is room for */
    VkDeviceAddress Shapes = 0;
    uint32 Most = 0;
    uint32 Unused = 0;
};
static_assert(sizeof(FShaderShapes) == 32, "The shaders that add debug shapes read 32 bytes");

// What the particles' shader gets
struct FParticleConstants final
{
    /** Where the scene's constants, the exposure, the particles and their emitters are */
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Exposure = 0;
    VkDeviceAddress Particles = 0;
    VkDeviceAddress Groups = 0;

    /** Which way is right and up for the eye, where it is in the world, and the scene's depth image */
    FVector Right;
    uint32 DepthTexture = 0;
    FVector Up;
    float NearClip = 0.0f;
    FVector Eye;
    uint32 Unused = 0;
};
static_assert(sizeof(FParticleConstants) == 80, "The particles' shader reads 80 bytes of push constants");

// The light and the fog over one draw of a 2D scene
struct FFlatShade final
{
    /** What Looks holds: the light at each place multiplies the color of the fog, and the light does not light what is drawn */
    static constexpr uint32 Glows = 1;
    static constexpr uint32 Unlit = 2;

    /** The picture of the light, and of how thick the fog is at each height, among all textures; 0 for what shows as it is */
    uint32 Light = 0;
    uint32 Looks = 0;

    /** The color of the fog, and how thick it is where it is thickest; 0 for none */
    FVector FogColor;
    float Fog = 0.0f;
};

// What the shader of 2D sprites gets
struct FSpriteConstants final
{
    /** For corners in the pixels of a view that is Size large */
    explicit FSpriteConstants(FVector2 Size)
        : Scale(FVector2(2.0f / Size.X, 2.0f / Size.Y))
    {
    }

    /** Multiplies a position */
    FVector2 Scale;

    /** Then is added */
    FVector2 Offset = FVector2(-1.0f, -1.0f);

    /** What FFlatShade says */
    FVector FogColor;
    float Fog = 0.0f;
    uint32 Light = 0;
    uint32 FogLooks = 0;
};
static_assert(sizeof(FSpriteConstants) == 40, "The shader of sprites reads 40 bytes of push constants");

// What the shader of the water of 2D scenes gets
struct FFlatWaterConstants final
{
    /** For corners in the pixels of a view that is Size large, of Water in the light and the fog that Shade says, over the texture InBehind */
    FFlatWaterConstants(FVector2 Size, const FDrawWater& Water, const FFlatShade& Shade, uint32 InBehind)
        : Scale(FVector2(2.0f / Size.X, 2.0f / Size.Y)),
          FogColor(Shade.FogColor),
          Fog(Shade.Fog),
          Color(FVector(Water.Color.R, Water.Color.G, Water.Color.B)),
          Clearness(LMathLibrary::Max(Water.Look.Clearness, 1.0f)),
          WaveHeight(LMathLibrary::Max(Water.Look.WaveHeight, 0.0f)),
          WaveLength(LMathLibrary::Max(Water.Look.WaveLength, 1.0f)),
          Flow(Water.Look.Flow),
          Foam(LMathLibrary::Max(Water.Look.Foam, 0.0f)),
          Light(Shade.Light),
          FogLooks(Shade.Looks),
          Behind(InBehind),
          Time(Water.Time),
          bCut(Water.bCut ? 1u : 0u)
    {
    }

    /** Multiplies a position, then is added */
    FVector2 Scale;
    FVector2 Offset = FVector2(-1.0f, -1.0f);

    /** What FFlatShade says */
    FVector FogColor;
    float Fog = 0.0f;

    /** What FDrawWater says */
    FVector Color;
    float Clearness = 1.0f;
    float WaveHeight = 0.0f;
    float WaveLength = 1.0f;
    float Flow = 0.0f;
    float Foam = 0.0f;

    /** What FFlatShade says, and the picture of what is behind the water, as large as the target, among all textures */
    uint32 Light = 0;
    uint32 FogLooks = 0;
    uint32 Behind = 0;
    float Time = 0.0f;
    uint32 bCut = 0;
};
static_assert(sizeof(FFlatWaterConstants) == 84, "The shader of 2D water reads 84 bytes of push constants");

// What the shader of the lights of 2D scenes gets
struct FFlatLightConstants final
{
    /** Where the lights of the view are, and for those with shadows how close what stops them is */
    VkDeviceAddress Lights = 0;
    VkDeviceAddress Closeness = 0;

    /** How one centimeter to the right and one up on the plane move a point in clip space without depth */
    FVector Right;

    /** The picture of the bumps that the lights shade, among all textures; 0 for a view without any */
    uint32 Bumps = 0;
    FVector Up;
    float Unused = 0.0f;
};

// What the shader of tiles gets
struct FTileConstants final
{
    /** Where the chunks in view are, and the cells of all of them */
    VkDeviceAddress Chunks = 0;
    VkDeviceAddress Cells = 0;

    /** The bottom left of the cell 0, 0 in clip space without depth, and how one cell to the right and one up move a point there */
    FVector Origin;
    uint32 Texture = 0;
    FVector Right;
    uint32 Light = 0;
    FVector Up;
    uint32 Tint = 0;

    /** The size of a picture, the way from one to the next, where the first starts, and the size of a pixel, as shares of the texture */
    FVector2 PictureSize;
    FVector2 Step;
    FVector2 First;
    FVector2 Pixel;

    /** How many pictures a row of the texture has, and how many there are */
    uint32 Columns = 1;
    uint32 Count = 0;

    /** The texture that holds the bumps, among all textures; 0 for flat tiles */
    uint32 NormalMap = 0;

    /** What FFlatShade says */
    uint32 FogLooks = 0;
    FVector FogColor;
    float Fog = 0.0f;
};
static_assert(sizeof(FTileConstants) == 128, "The shader of tiles reads 128 bytes of push constants");

// What the outline's mask shader gets
struct FOutlineMaskConstants final
{
    /** Eye-relative world space to clip space */
    FMatrix44 ViewProjection;

    /** The eye, relative to the world's origin */
    FVector Eye;

    /** 0 for the full outline, 1 for the faint one */
    uint32 Group = 0;

    /** Where the scene's primitives are, each one's place and mesh */
    VkDeviceAddress Primitives = 0;

    /** Where the scene's sections are, each a run of one primitive's triangles */
    VkDeviceAddress Sections = 0;

    /** Where FWindConstants is; zero when nothing sways */
    VkDeviceAddress Wind = 0;

    /** The scene's depth image */
    uint32 DepthTexture = 0;

    /** 1 for a view without perspective */
    uint32 Orthographic = 0;

    /** How far the depth image is drawn aside, as a share of the picture */
    FVector2 Shift;
};

// What the smoothing of edges gets
struct FAntiAliasConstants final
{
    /** Where the scene's constants and the exposure are */
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Exposure = 0;

    /** The ray through the middle of the picture, and from there to its right and top edge, with this frame's images */
    FVector Forward;
    uint32 Light = 0;
    FVector Right;
    uint32 Depth = 0;
    FVector Up;
    uint32 Velocity = 0;

    /** The picture that last frame left, and which of its pixels show something thin */
    uint32 History = 0;
    uint32 Thin = 0;

    /** How bright each tile of the picture was drawn in this frame and the last, and how much that changed */
    uint32 Tiles = 0;
    uint32 LastTiles = 0;

    /** The share of this frame in the new picture */
    float Share = 1.0f;

    /** How far the near plane is from the eye, in centimeters */
    float NearClip = 0.0f;
};

// What the outline shader gets
struct FOutlineConstants final
{
    /** The line's color, in display values */
    FLinearColor Color;

    /** One pixel of the mask, as a share of its size */
    FVector2 Texel;

    /** The mask's texture index */
    uint32 Mask = 0;

    /** Pixels per point of the display */
    float Scale = 0.0f;
};

// What the grid shader gets, along the grid's two sides and up, in centimeters
struct FGridConstants final
{
    /** Where the middle of the picture looks, and the eye's height above the plane */
    FVector Forward;
    float Height = 0.0f;

    /** The way to the picture's right edge a centimeter in front of the eye, and the lines' color */
    FVector Right;
    FColor Color;

    /** The same to its top edge, and the color of the line along the first side, through the origin */
    FVector Up;
    FColor ColorX;

    /** The eye's place inside the largest square, and from the origin */
    FVector2 Place;
    FVector2 FromOrigin;

    /** The part of the target the scene covers, in pixels */
    FVector2 ViewportPosition;
    FVector2 ViewportSize;

    /** The depth a centimeter in front of the eye or, without perspective, the plane's */
    float Depth = 0.0f;

    /** The color of the line along the second side, through the origin */
    FColor ColorY;

    /** The scene's depth image, and 1 for a view without perspective */
    uint32 DepthTexture = 0;
    uint32 Orthographic = 0;

    /** The least width of a line, in pixels */
    float Least = 0.0f;

    /** How far the depth image is drawn aside, as a share of the picture */
    float ShiftX = 0.0f;
    float ShiftY = 0.0f;
};

// What the shader that draws the wind over the ground gets
struct FWindViewConstants final
{
    /** Where FWindConstants and FPostProcessScene are, and FShaderShapes for the arrows */
    VkDeviceAddress Wind = 0;
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Shapes = 0;

    /** The part of the target the scene covers, in pixels */
    FVector2 ViewportPosition;
    FVector2 ViewportSize;

    /** What to draw: 1 for the arrows, 2 for the speed of the air, and 4 for what is pushed aside, added up */
    uint32 Shown = 0;

    /** The colors of the arrows, of those that a wind source moves, of what is pushed aside and its arrows, and of the speeds */
    FColor WindColor;
    FColor SourceColor;
    FColor PushColor;
    FColor PushArrowColor;
    FColor SpeedColors[5];
};

// What the shaders of the sky's tables get
struct FSkyTableConstants final
{
    /** The direction of the sun, and how high the eye is above the ground, in kilometers */
    FVector SunDirection;
    float Height = 0.0f;

    /** How much of the light the ground sends back up, and the planet's radius in kilometers */
    FVector GroundColor;
    float PlanetRadius = 0.0f;

    /** How much air there is, and how much haze, as times the Earth's */
    float AirDensity = 0.0f;
    float Haze = 0.0f;

    /** The tables made before the one drawn; 0 for the ground's light where it is not made yet */
    uint32 Transmittance = 0;
    uint32 Scattering = 0;
    uint32 GroundLight = 0;
};

// What the shader that lights the scene from the sky gets
struct FSkyLightConstants final
{
    /** Where the scene's constants are */
    VkDeviceAddress Scene = 0;

    /** How high the eye is above the ground, and the planet's radius, in kilometers */
    float Height = 0.0f;
    float PlanetRadius = 0.0f;

    /** The share of light the ground sends back up, and the sine of the meshes' light height */
    FVector GroundColor;
    float LightCosine = 0.0f;

    /** 1 when that light is the moon's */
    uint32 Moonlight = 0;

    /** The tables */
    uint32 Transmittance = 0;
    uint32 SkyView = 0;
    uint32 GroundLight = 0;
};

// What the sky's shader gets
struct FSkyConstants final
{
    /** Where the scene's constants and the view's exposure are */
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Exposure = 0;

    /** How high the eye is above the ground, and the planet's radius, in kilometers */
    float Height = 0.0f;
    float PlanetRadius = 0.0f;

    /** 1 to draw the planet's ground */
    uint32 ShowGround = 0;
    uint32 Unused0 = 0;

    /** Where the middle of the picture looks, and the first table */
    FVector Forward;
    uint32 Transmittance = 0;

    /** The way to the picture's right edge a centimeter in front of the eye, and the sky view */
    FVector Right;
    uint32 SkyView = 0;

    /** The same to its top edge */
    FVector Up;
};

// What the stars' shader gets
struct FStarConstants final
{
    /** Where the scene's constants, the view's exposure and the stars are */
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Exposure = 0;
    VkDeviceAddress Stars = 0;

    /** A pixel as a share of the picture, -1 to 1, and half a star's square width */
    FVector2 Pixel;
    float Radius = 0.0f;

    /** 1 when the planet's ground is drawn */
    uint32 ShowGround = 0;

    /** How high the eye is above the ground, and the planet's radius, in kilometers */
    float Height = 0.0f;
    float PlanetRadius = 0.0f;

    /** The tables of the sky */
    uint32 Transmittance = 0;
    uint32 SkyView = 0;
};

// What the fog's shaders get
struct FFogConstants final
{
    /** Where the scene's constants and the view's exposure are */
    VkDeviceAddress Scene = 0;
    VkDeviceAddress Exposure = 0;

    /** Where the middle of the picture looks, and the scene's depth image */
    FVector Forward;
    uint32 Depth = 0;

    /** The way to the right edge a centimeter ahead, and the fog shadow image, 0 for none */
    FVector Right;
    uint32 Shafts = 0;

    /** The same to its top edge, and the view of the sky, 0 for no haze */
    FVector Up;
    uint32 SkyView = 0;

    /** The share of light the fog sends on, and how much it takes away per centimeter, 0 for no fog */
    FVector FogColor;
    float FogLoss = 0.0f;

    /** How high the eye is above the thickest fog, and the height it thins over, in centimeters */
    float FogAbove = 0.0f;
    float FogHeight = 0.0f;

    /** The nearest distance seen, in centimeters, and the sky's first table */
    float NearClip = 0.0f;
    uint32 Transmittance = 0;

    /** The meshes' light on the ground at noon in lux, and the eye's height in kilometers */
    FVector SunLight;
    float Height = 0.0f;

    /** The planet's radius in kilometers, 0 without a sky, and its air */
    float PlanetRadius = 0.0f;
    float AirDensity = 0.0f;
    float Haze = 0.0f;

    /** 1 when the fog glows around the sun everywhere, 0 for only over the sky and far surfaces */
    uint32 Glow = 0;
};

// What the shader that makes the images of the clouds' noise gets
struct FCloudNoiseConstants final
{
    /** How many texels the volume has to each side; 0 for the weather */
    uint32 Size = 0;
};

// What the clouds' shaders get
struct FCloudMarchConstants final
{
    /** Where the scene's constants are */
    VkDeviceAddress Scene = 0;

    /** How high the eye is above the ground, and the planet's radius, in kilometers */
    float Height = 0.0f;
    float PlanetRadius = 0.0f;

    /** Where the middle of the picture looks, and the scene's depth image */
    FVector Forward;
    uint32 Depth = 0;

    /** The way to the picture's right edge, and the nearest distance seen, in centimeters */
    FVector Right;
    float NearClip = 0.0f;
    FVector Up;
    uint32 Marched = 0;

    /** How long the steps are, as times the best */
    float StepLength = 1.0f;
};

// What the bloom shaders get
struct FBloomConstants final
{
    /** A pixel of the image read, as a share of its size */
    FVector2 SourceTexel;

    /** The image read */
    uint32 Source = 0;

    /** 1 for the first step down */
    uint32 First = 0;
};

// What the exposure shader gets
struct FExposureConstants final
{
    /** Where the exposure is */
    VkDeviceAddress Exposure = 0;

    /** The scene light image's texture index */
    uint32 Texture = 0;

    /** Seconds since the last frame */
    float DeltaTime = 0.0f;

    /** The set exposure value and the compensation */
    float ManualEv100 = 0.0f;
    float Compensation = 0.0f;

    /** 1 to measure */
    uint32 Automatic = 0;

    /** The range automatic exposure stays in, and how fast it follows */
    float MinimumEv100 = 0.0f;
    float MaximumEv100 = 0.0f;
    float Speed = 0.0f;
};

// What the probe shader gets
struct FProbeConstants final
{
    /** Where the exposure and the result are */
    VkDeviceAddress Exposure = 0;
    VkDeviceAddress Result = 0;

    /** The scene light image's texture index, and the pixel read */
    uint32 Texture = 0;
    uint32 X = 0;
    uint32 Y = 0;

    /** 0 for AgX, 1 for PBR Neutral */
    uint32 Tonemapper = 0;
};

// What the probe shader writes
struct FProbeResult final
{
    /** The light in nits per color, and the pixel's coverage */
    FLinearColor Light;

    /** The view's exposure value, and what scene light is multiplied by */
    float Ev100 = 0.0f;
    float Exposure = 0.0f;
    float Unused[2] = {};

    /** The pixel as the picture shows it, and what this frame alone saw at its place in it: in the colors of the display, with how much
     * of it the scene covers */
    FLinearColor Shown;
    FLinearColor Seen;
};

// The exposure as the shaders keep it
struct FExposureState final
{
    /** The exposure value it was set from, and what scene nits are multiplied by */
    float Ev100 = 0.0f;
    float Exposure = 0.0f;

    /** The new exposure over the one the scene was drawn with */
    float Scale = 0.0f;

    /** 1 once measured */
    float Measured = 0.0f;

    /** At exposure value EV100 the brightest luminance kept is this times 2^EV100 nits */
    static constexpr float Calibration = 1.2f;

    /** The exposure, what luminance in nits is multiplied by, at the exposure value Ev100 */
    [[nodiscard]] static float FromEv100(float Ev100) { return 1.0f / (Calibration * LMathLibrary::Exp2(Ev100)); }

    /** The exposure value that gives the exposure Exposure */
    [[nodiscard]] static float ToEv100(float Exposure) { return LMathLibrary::Log2(1.0f / (Calibration * Exposure)); }
};

// How the wind moves a part of a mesh, as the shaders read it
struct FGpuSway final
{
    /** How far each centimeter of it bends in the usual wind, in radians */
    float Bend = 0.0f;

    /** How often it swings in a second, in whole thousandths, so that the time can start again */
    float Swings = 0.0f;

    /** How far its parts shake in the usual wind, in centimeters */
    float Flutter = 0.0f;

    /** Where it is held, numbered as EWindHold */
    uint32 HeldAt = 0;
};

// What moves a placed mesh in one frame
struct FGpuSwayForce final
{
    /** The air that sources move where it stands, and the gust, as times the usual wind */
    FVector Air;
    float Gust = 0.0f;

    /** The most that something pushes it aside, from 0 to 1 */
    float Push = 0.0f;
};

// How the GPU moves a placed mesh in one frame, written by whatever moves it
struct FGpuMovement final
{
    /** How far any part of it is from where it rests, at the most, in centimeters */
    float Reach = 0.0f;

    /** How far any part of it went since the frame before, at the most, in centimeters */
    float Moved = 0.0f;
};

// A way that the wind moves placed meshes: the most that each value of their parts is, for what stands and what hangs
struct FGpuSwayKind final
{
    FGpuSway Stands;
    FGpuSway Hangs;
};

// How one run of a mesh's triangles looks, as the mesh shader reads it from the material buffer
struct FGpuMaterial final
{
    /** Linear base color and opacity */
    FLinearColor BaseColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

    /** The light the surface gives off itself, in nits: red, green and blue */
    FVector Emissive;

    /** Points whose coverage is below this are cut out; 0 for a surface drawn whole */
    float AlphaCutoff = 0.0f;

    /** 0 for non-metals, 1 for metals */
    float Metallic = 0.0f;

    /** 0 for a mirror, 1 for chalk */
    float Roughness = 0.5f;

    /** How strongly the normal image tilts the surface */
    float NormalScale = 1.0f;

    /** How much of the occlusion image applies */
    float OcclusionStrength = 1.0f;

    /** The base color image's place among all textures; 0 for none, which reads as plain white */
    uint32 BaseColorTexture = 0;

    /** The normal image's place among all textures; 0 for none */
    uint32 NormalTexture = 0;

    /** The metal (blue) and roughness (green) image's place among all textures; 0 for none */
    uint32 MetalRoughTexture = 0;

    /** The occlusion image's place among all textures; 0 for none */
    uint32 OcclusionTexture = 0;

    /** The emissive image's place among all textures; 0 for none */
    uint32 EmissiveTexture = 0;

    /** How many cells across the images are split into */
    uint32 CellColumns = 1;

    /** How many cells down the images are split into */
    uint32 CellRows = 1;

    /** How many times the images repeat across the texture coordinates; 1 for a material with layers */
    float Tiling = 1.0f;

    /** How many layers follow in the next slots; 0 for a plain material */
    uint32 LayerCount = 0;

    /** The image whose channels weigh the first four layers, or, in every fourth layer, it and the next three; 0 for none */
    uint32 LayerWeightsTexture = 0;

    /** The color of the grid's lines, packed, as display values */
    uint32 LineColor = 0;

    /** How wide a square of the grid is, in centimeters; 0 for no grid */
    float Square = 0.0f;

    /** In every fourth layer, the image over the weights of it and the next three; 0 for none */
    uint32 PaintTexture = 0;

    /** The columns and rows of the layers' paint images whose outer pixels lie on the edges; 1 for plain images */
    uint32 PaintColumns = 1;
    uint32 PaintRows = 1;

    /** How much the height in the layers' alpha sharpens the seams between them */
    float HeightBlend = 0.0f;

    /** How many times a layer repeats for each centimeter along X and Y on steep ground; 0 stretches it from above */
    float SideRepeatX = 0.0f;
    float SideRepeatY = 0.0f;

    /** FWaterLook, for water */
    float Clearness = 0.0f;
    float WaveHeight = 0.0f;
    float WaveLength = 0.0f;
    float Flow = 0.0f;
    float Foam = 0.0f;

    /** 1 when its back is lit like its front */
    uint32 BackAlike = 0;

    /** The shader of the graph that it is made of, whose numbers follow in the next slots; 0 for none */
    uint32 Graph = 0;
    uint32 Unused[3] = {};
};
static_assert(sizeof(FGpuMaterial) == 160, "The mesh shader reads 160 bytes per material");
static_assert(sizeof(FGpuMaterial) % 16 == 0, "The numbers of a graph are read four at a time");
