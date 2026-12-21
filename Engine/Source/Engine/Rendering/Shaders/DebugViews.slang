// The colors of the debug views, shared by the scene shaders' debug entry points
module DebugViews;

import Common;

// The view modes, numbered as the engine numbers them

// The lit scene
public static const uint DebugLit = 0;

// Each surface in its base color, without light
public static const uint DebugUnlit = 1;

// The light alone, on surfaces of middle gray
public static const uint DebugLighting = 2;

// The edges of the triangles, in one gray
public static const uint DebugWireframe = 3;

// Each layer of surface adds the ramp's first color, so a pixel shows how many layers it drew
public static const uint DebugComplexity = 4;

// Each GPU draw in a color of its own
public static const uint DebugDraws = 6;

// Each placed mesh in a color of its own
public static const uint DebugInstances = 7;

// The mip level each pixel's texture reads, as the ramp's colors from full size on
public static const uint DebugMipLevels = 8;

// Which of the sun's shadow cascades holds each pixel, as the ramp's colors from the nearest on
public static const uint DebugShadowCascades = 9;

// Whether each pixel's shadow region was drawn this frame, as the ramp's colors
public static const uint DebugShadowRegions = 10;

// Each placed mesh that moved this step in the ramp's first color, over the others in gray
public static const uint DebugMoved = 11;

// Each cluster, or placed mesh drawn whole, in the ramp's color of the level of detail it draws
public static const uint DebugLod = 12;

// Each placed mesh sent to the GPU this frame in the ramp's first color, over the others in gray
public static const uint DebugUploaded = 13;

// Each placed mesh by whether the camera saw it last or the second pass found it
public static const uint DebugOcclusion = 14;

// How many point and spot lights reach each pixel's cell of the light grid
public static const uint DebugLightCells = 15;

// Each cluster in a color of its own
public static const uint DebugClusters = 16;

// Each cluster by whether the camera draws it, or why it does not
public static const uint DebugClusterCull = 17;

// How far each pixel's level of detail strays from the full mesh, in pixels
public static const uint DebugLodError = 18;

// Each block of clusters, which culling can skip as one, in a color of its own
public static const uint DebugClusterBlocks = 19;

// The cluster of a pixel whose mesh is drawn whole
public static const uint NoCluster = 0xFFFFFFFFu;

// Where a pixel lies in the sun's shadow, as the shadow region ramp numbers it
public static const uint ShadowNone = 0;

// In a cascade drawn every frame
public static const uint ShadowEveryFrame = 1;

// In the kept cascade, which did not draw its region this frame
public static const uint ShadowKept = 2;

// In the kept cascade, which drew its region again this frame
public static const uint ShadowRedrawn = 3;

// On a shadow caster moving lately, which the kept cascade draws each frame
public static const uint ShadowMoving = 4;

// The cascade of a pixel that no shadow cascade holds
public static const uint NoCascade = 4;

// The color of pixels with no texture in the mip view and past the cascade shadows
static const float3 NoValue = float3(0x73, 0x73, 0x73) / 255.0;

// What the debug entry points know of one pixel
public struct FDebugPixel
{
    // The surface's linear base color, texture and tint together
    public float3 BaseColor;

    // How much the surface faces the eye, from 0.35 edge on to 1 head on
    public float Shade;

    // Its draw among the scene's, and the lasting number of its placed mesh
    public uint Draw;
    public uint Instance;

    // The mip level its texture reads; below 0 without a texture
    public float MipLevel;

    // The nearest shadow cascade that holds it, or NoCascade, and where it lies in the shadow
    public uint Cascade;
    public uint Region;

    // Whether its placed mesh moved this step
    public bool bMoved;

    // The level of detail its cluster or placed mesh draws, and how many pixels that strays from the full mesh
    public uint Lod;
    public float LodError;

    // Whether its placed mesh was sent to the GPU this frame
    public bool bUploaded;

    // Whether its placed mesh casts shadows and moved lately
    public bool bMovingCaster;

    // Whether occlusion culling's second pass drew it
    public bool bSecondPass;

    // How many lights its cell of the light grid names, and whether that is all it can
    public uint LightCount;
    public bool bLightsFull;

    // Its cluster among its section's, or NoCluster, and why the camera culled it, as Cluster values
    public uint Cluster;
    public uint ClusterReason;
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
float3 LodErrorColor(float Error, float4 Ramp[8])
{
    return Error <= 0.0 ? NoValue : Ramp[clamp(int(floor(log2(Error))) + 4, 0, 6)].rgb;
}

// The color of Pixel in the view Mode, which may draw with the colors of Ramp
public float3 DebugColor(uint Mode, FDebugPixel Pixel, float4 Ramp[8])
{
    switch (Mode)
    {
    case DebugUnlit:
        return Pixel.BaseColor;
    case DebugWireframe:
        return float3(0.323, 0.366, 0.451);
    case DebugComplexity:
        return Ramp[0].rgb;
    case DebugDraws:
        return HashColor(Pixel.Draw) * Pixel.Shade;
    case DebugInstances:
        return HashColor(Pixel.Instance) * Pixel.Shade;
    case DebugMipLevels:
        return (Pixel.MipLevel < 0.0 ? NoValue : Ramp[min(uint(Pixel.MipLevel), 7)].rgb) * Pixel.Shade;
    case DebugShadowCascades:
        return (Pixel.Cascade < NoCascade ? Ramp[Pixel.Cascade].rgb : NoValue) * Pixel.Shade;
    case DebugShadowRegions:
        return Ramp[Pixel.bMovingCaster ? ShadowMoving : Pixel.Region].rgb * Pixel.Shade;
    case DebugMoved:
        return Highlight(Pixel.bMoved, Pixel, Ramp);
    case DebugLod:
        return Ramp[min(Pixel.Lod, 7)].rgb * Pixel.Shade;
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
    case DebugLodError:
        return LodErrorColor(Pixel.LodError, Ramp) * Pixel.Shade;
    default:
        return float3(1.0, 0.0, 1.0);
    }
}
