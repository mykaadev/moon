// The colors of the debug views, shared by the scene shaders' debug entry points
module DebugViews;

import Common;

// The debug colors, numbered as EViewColor numbers them

// Each surface in its base color, without light
public static const uint DebugUnlit = 1;

// The light alone, on surfaces of middle gray
public static const uint DebugLighting = 2;

// The edges of all triangles in one gray
public static const uint DebugEdge = 3;

// The ramp's first color, which adds up where a pixel is drawn again
public static const uint DebugStep = 4;

// Each GPU draw in a color of its own
public static const uint DebugDraws = 5;

// Each placed mesh in a color of its own
public static const uint DebugInstances = 6;

// Each triangle in a color of its own
public static const uint DebugTriangles = 7;

// The mip level each pixel's texture reads, as the ramp's colors from full size on
public static const uint DebugMipLevels = 8;

// The level of shadow pages that each pixel reads, as the ramp's colors from the sharpest on
public static const uint DebugShadowLevels = 9;

// Each shadow page in a color of its own
public static const uint DebugShadowPages = 10;

// Whether each pixel's shadow page was drawn this frame, as the ramp's colors
public static const uint DebugShadowUpdates = 11;

// Each placed mesh that moved this step in the ramp's first color, over the others in gray
public static const uint DebugMoved = 12;

// Each placed mesh sent to the GPU this frame in the ramp's first color, over the others in gray
public static const uint DebugUploaded = 13;

// Each placed mesh by whether the camera saw it last or the second pass found it
public static const uint DebugOcclusion = 14;

// How many point and spot lights reach each pixel's cell of the light grid
public static const uint DebugLightCells = 15;

// Each cluster in a color of its own
public static const uint DebugClusters = 16;

// Each block of clusters, which culling can skip as one, in a color of its own
public static const uint DebugClusterBlocks = 17;

// Each cluster in the ramp's color of how often its triangles were made simpler
public static const uint DebugClusterLevels = 18;

// Each cluster by whether the camera draws it, or why it does not
public static const uint DebugClusterCull = 19;

// How far each pixel's cluster strays from the full mesh, in pixels
public static const uint DebugDetailError = 20;

// How far each pixel moved on the picture since last frame, as the ramp's colors
public static const uint DebugVelocity = 21;

// The way each surface faces, normal maps included
public static const uint DebugNormals = 22;

// Each scene group, which culling can skip as one, in a color of its own
public static const uint DebugSceneGroups = 23;

// The cluster of a pixel whose mesh is drawn whole
public static const uint NoCluster = 0xFFFFFFFFu;

// What a pixel's shadow page is, as the ramp of the shadow updates numbers it
public static const uint ShadowNone = 0;

// Kept from the frames before
public static const uint ShadowKept = 1;

// Drawn this frame
public static const uint ShadowRedrawn = 2;

// One of a coarser level, as the one it needs is not there yet
public static const uint ShadowCoarser = 3;

// The level of a pixel that no shadow page holds
public static const uint NoShadowLevel = 0xFFFFFFFFu;

// The color of pixels with no texture in the mip view and past the shadows
static const float3 NoValue = float3(0x73, 0x73, 0x73) / 255.0;

// What the debug entry points know of one pixel
public struct FDebugPixel
{
    // The surface's linear base color, texture and tint together
    public float3 BaseColor;

    // The way the surface faces in the world
    public float3 Normal;

    // How much the surface faces the eye, from 0.35 edge on to 1 head on
    public float Shade;

    // Its draw among the scene's, and the lasting number of its placed mesh
    public uint Draw;
    public uint Instance;

    // The scene group its placed mesh is in, only in the view of groups
    public uint Group;

    // The number of its triangle among all in the view, only in the view of triangles
    public uint Triangle;

    // The mip level its texture reads; below 0 without a texture
    public float MipLevel;

    // The shadow page it reads: its level, or NoShadowLevel, its place in the pool, and what it is
    public uint ShadowLevel;
    public uint ShadowPage;
    public uint ShadowState;

    // Whether its placed mesh moved this step
    public bool bMoved;

    // How often the triangles of its cluster were made simpler, and how many pixels they stray from the full mesh
    public uint Level;
    public float DetailError;

    // Whether its placed mesh was sent to the GPU this frame
    public bool bUploaded;

    // Whether occlusion culling's second pass drew it
    public bool bSecondPass;

    // How many lights its cell of the light grid names, and whether that is all it can
    public uint LightCount;
    public bool bLightsFull;

    // Its cluster among its section's, or NoCluster, and why the camera culled it, as Cluster values
    public uint Cluster;
    public uint ClusterReason;

    // How far it moved on the picture since last frame, in pixels
    public float Speed;
};

// A color of its own for Value, bright enough to read against its neighbors' colors
public float3 HashColor(uint Value)
{
    // Zero would hash to the darkest gray, so values count from one
    uint Hash = (Value + 1) * 0x9E3779B9u;
    Hash ^= Hash >> 16;
    Hash *= 0x7FEB352Du;
    Hash ^= Hash >> 15;
    const float3 Channels = float3((Hash >> 8) & 0xFF, (Hash >> 16) & 0xFF, (Hash >> 24) & 0xFF);
    return Channels / 255.0 * 0.75 + 0.25;
}

// Pixel in the ramp's first color when bShown, else in a dim gray of its base color
float3 Highlight(bool bShown, FDebugPixel Pixel, float4 Ramp[8])
{
    return (bShown ? Ramp[0].rgb : float3(sqrt(Luminance(Pixel.BaseColor)) * 0.6)) * Pixel.Shade;
}

// The ramp's color for Count lights, one color per doubling and the last for a full cell
float3 LightCellColor(uint Count, bool bFull, float4 Ramp[8])
{
    if (Count == 0)
    {
        return NoValue;
    }
    return Ramp[bFull ? 7 : min(uint(firstbithigh(Count)), 6)].rgb;
}

// The ramp's color for a level that strays Error pixels: none for the full mesh, then one color per doubling
float3 DetailErrorColor(float Error, float4 Ramp[8])
{
    return Error <= 0.0 ? NoValue : Ramp[clamp(int(floor(log2(Error))) + 4, 0, 6)].rgb;
}

// The ramp's color for a pixel that moved Speed pixels: none for a still one, then one color per doubling
float3 SpeedColor(float Speed, float4 Ramp[8])
{
    return Speed < 0.02 ? NoValue : Ramp[clamp(int(floor(log2(Speed))) + 2, 0, 6)].rgb;
}

// The color of Pixel in the view Mode, which may draw with the colors of Ramp
public float3 DebugColor(uint Mode, FDebugPixel Pixel, float4 Ramp[8])
{
    switch (Mode)
    {
    case DebugUnlit:
        return Pixel.BaseColor;
    case DebugEdge:
        return float3(0.323, 0.366, 0.451);
    case DebugStep:
        return Ramp[0].rgb;
    case DebugDraws:
        return HashColor(Pixel.Draw) * Pixel.Shade;
    case DebugTriangles:
        return HashColor(Pixel.Triangle) * Pixel.Shade;
    case DebugInstances:
        return HashColor(Pixel.Instance) * Pixel.Shade;
    case DebugMipLevels:
        return (Pixel.MipLevel < 0.0 ? NoValue : Ramp[min(uint(Pixel.MipLevel), 7)].rgb) * Pixel.Shade;
    case DebugShadowLevels:
        return (Pixel.ShadowLevel == NoShadowLevel ? NoValue : Ramp[Pixel.ShadowLevel % 8].rgb) * Pixel.Shade;
    case DebugShadowPages:
        return (Pixel.ShadowLevel == NoShadowLevel ? NoValue : HashColor(Pixel.ShadowPage)) * Pixel.Shade;
    case DebugShadowUpdates:
        return Ramp[Pixel.ShadowState].rgb * Pixel.Shade;
    case DebugMoved:
        return Highlight(Pixel.bMoved, Pixel, Ramp);
    case DebugClusterLevels:
        return Ramp[min(Pixel.Level, 7)].rgb * Pixel.Shade;
    case DebugUploaded:
        return Highlight(Pixel.bUploaded, Pixel, Ramp);
    case DebugOcclusion:
        return Ramp[Pixel.bSecondPass ? 1 : 0].rgb * Pixel.Shade;
    case DebugLightCells:
        return LightCellColor(Pixel.LightCount, Pixel.bLightsFull, Ramp) * Pixel.Shade;
    case DebugClusters:
        return (Pixel.Cluster == NoCluster ? NoValue : HashColor(Pixel.Cluster + Pixel.Draw * 7919)) * Pixel.Shade;
    case DebugClusterCull:
        return (Pixel.Cluster == NoCluster ? NoValue : Ramp[Pixel.ClusterReason].rgb) * Pixel.Shade;
    case DebugClusterBlocks:
        return (Pixel.Cluster == NoCluster ? NoValue : HashColor(Pixel.Cluster / 64 + Pixel.Draw * 7919)) * Pixel.Shade;
    case DebugDetailError:
        return DetailErrorColor(Pixel.DetailError, Ramp) * Pixel.Shade;
    case DebugVelocity:
        return SpeedColor(Pixel.Speed, Ramp) * Pixel.Shade;
    case DebugNormals:
        return Pixel.Normal * 0.5 + 0.5;
    case DebugSceneGroups:
        return HashColor(Pixel.Group) * Pixel.Shade;
    default:
        return float3(1.0, 0.0, 1.0);
    }
}
