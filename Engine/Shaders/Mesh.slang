// Meshes lit in physical units: the sun's light in lux, the sky's in nits, surfaces described
// by their base color, metalness and roughness. The sun's light is shadowed by cascaded shadow
// maps. The result is scene luminance in nits, scaled by the exposure the last frame measured
// so that it fits in half floats. A second fragment entry draws the debug views instead

import DebugViews;

// One cascade of the sun's shadow map
struct FCascade
{
    // Eye-relative world space to the cascade's clip space, by column
    float4 ViewProjection[4];

    // Where its tile lies in the shared map: offset, then size, as shares of the map
    float4 Tile;

    // Centimeters across one texel, depth per centimeter along the light, and one texel as a share of the tile
    float TexelSize;
    float DepthPerCentimeter;
    float TileTexel;

    // Its map
    uint TextureIndex;

    // For the kept cascade, the regions of its map drawn again this frame: bit Row * 8 + Column, low word first
    uint2 RedrawnRegions;

    // 1 for the kept cascade, which is drawn only where its casters changed
    uint Kept;
    uint Unused;
};

struct FSceneConstants
{
    // World to clip space, by column
    float4 ViewProjection[4];

    // Where the eye is, in the world
    float3 Eye;
    float Unused0;

    // The direction the sun's light travels
    float3 SunDirection;
    float Unused1;

    // The sun's illuminance in lux, times its color
    float3 SunLight;
    float Unused2;

    // The sky's luminance in nits, times its color, the same from every direction
    float3 AmbientLight;
    float Unused3;

    // The sun's shadow cascades, nearest first
    FCascade Cascades[4];

    // Which way the eye looks, and how many cascades there are; 0 for no shadows
    float3 ViewForward;
    uint CascadeCount;

    // How far shadows reach in centimeters, and the biases in texels
    float ShadowDistance;
    float DepthBias;
    float NormalBias;

    // 1 for a view without perspective
    uint Orthographic;

    // What the debug entry point shows
    uint ViewMode;
    uint3 Unused4;

    // The colors the debug entry point draws with, in display space
    float4 Ramp[8];
};

struct FExposure
{
    // The exposure value it was set from
    float Ev100;

    // Scene luminance in nits times this is what the tonemapper reads
    float Exposure;

    // The new exposure over the one the scene was drawn with
    float Scale;

    // 1 once measured
    float Measured;
};

// One placed mesh run: where it is and how its surface looks
struct FInstance
{
    // Mesh to world space, by column, relative to the eye
    float4 World[4];

    // Linear base color and opacity
    float4 BaseColor;

    // Light the surface gives off itself, in nits
    float3 Emissive;

    // Bit 0 when it casts shadows, bit 1 when it moved this step
    uint Flags;

    // The sphere around it in the world: center and radius
    float4 Sphere;

    float Metallic;
    float Roughness;

    // The base color texture's index; 0 is plain white
    uint Texture;

    // Its draw among the scene's
    uint Batch;
};

struct FMeshConstants
{
    FSceneConstants* Scene;
    FExposure* Exposure;
    FInstance* Instances;

    // The instances each draw shows, after culling
    uint* Visible;
};

[[vk::push_constant]]
ConstantBuffer<FMeshConstants> Draw;

// Every loaded texture, by its index, repeated past its edges
[[vk::binding(1, 0)]]
Sampler2D WrappedTextures[];

// Every depth map, by its index, read compared with a depth
[[vk::binding(2, 0)]]
Sampler2DShadow ShadowMaps[];

// The share of a cascade's tile, at its edges, over which it blends into the next cascade
static const float CascadeBlend = 0.08;

// The share of the shadow distance over which shadows fade out
static const float ShadowFade = 0.1;

// The most the depth bias grows on a surface leaning away from the sun, in times the bias
static const float MaxSlope = 4.0;

static const float Pi = 3.14159265;

// Middle gray, as a base color
static const float MiddleGray = 0.18;

struct FVertexInput
{
    float3 Position : POSITION;
    float3 Normal : NORMAL;
    float2 TextureCoordinate : TEXCOORD0;
};

struct FVertexOutput
{
    float4 Position : SV_Position;
    float3 WorldPosition : POSITION;
    float3 Normal : NORMAL;
    float2 TextureCoordinate : TEXCOORD0;
    nointerpolation uint Instance : INSTANCE;
};

// Point moved by the matrix given by its columns
float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}

// How much of the sun reaches Position through cascade Index, filtered over about four texels;
// false when Position is outside the cascade. Edge is how far inside its tile it is. Slope is
// how steeply the surface leans away from the sun, as the tangent of the angle
bool SampleCascade(uint Index, float3 Position, float3 Normal, float Slope, out float Lit, out float Edge)
{
    const FCascade Cascade = Draw.Scene.Cascades[Index];
    Lit = 1.0;

    // Moved out along the normal by a few texels, so a surface does not shadow itself
    const float3 Moved = Position + Normal * (Draw.Scene.NormalBias * Cascade.TexelSize);
    const float4 Clip = Transform(Cascade.ViewProjection, float4(Moved, 1.0));
    const float2 Local = Clip.xy * 0.5 + 0.5;

    // The texels at the tile's edges are left for the filter
    Edge = min(min(Local.x, 1.0 - Local.x), min(Local.y, 1.0 - Local.y)) - 3.0 * Cascade.TileTexel;
    if (Edge <= 0.0 || Clip.z <= 0.0)
    {
        return false;
    }

    // Reversed depth: the surface is lit where its depth, moved toward the sun, is at least the map's.
    // The filter reads texels a texel away, which a leaning surface passes nearer the sun, so the bias grows with the slope
    const float Reference = Clip.z + Draw.Scene.DepthBias * (1.0 + Slope) * Cascade.TexelSize * Cascade.DepthPerCentimeter;
    const float2 Point = Cascade.Tile.xy + Local * Cascade.Tile.zw;
    const float2 MapTexel = Cascade.TileTexel * Cascade.Tile.zw;
    float Sum = 0.0;
    for (int Y = -1; Y <= 1; ++Y)
    {
        for (int X = -1; X <= 1; ++X)
        {
            Sum += ShadowMaps[NonUniformResourceIndex(Cascade.TextureIndex)].SampleCmpLevelZero(Point + float2(X, Y) * MapTexel, Reference);
        }
    }
    Lit = Sum / 9.0;
    return true;
}

// How much of the sun reaches Position, whose normal is Normal and faces the sun by NdotL, from 0 in full shadow to 1
float SunShadow(float3 Position, float3 Normal, float NdotL)
{
    const uint Count = Draw.Scene.CascadeCount;
    if (Count == 0)
    {
        return 1.0;
    }

    // Without perspective, cascades lie around the eye, both ways along the view
    const float Along = dot(Position, Draw.Scene.ViewForward);
    const float Distance = Draw.Scene.Orthographic != 0 ? abs(Along) * 2.0 : Along;
    if (Distance >= Draw.Scene.ShadowDistance)
    {
        return 1.0;
    }
    const float Slope = min(sqrt(saturate(1.0 - NdotL * NdotL)) / max(NdotL, 0.05), MaxSlope);
    float Lit = 1.0;
    for (uint Index = 0; Index < Count; ++Index)
    {
        float Edge;
        if (!SampleCascade(Index, Position, Normal, Slope, Lit, Edge))
        {
            continue;
        }

        // Near the tile's edge it blends into the next cascade, so the change in sharpness has no seam
        float NextLit;
        float NextEdge;
        if (Edge < CascadeBlend && Index + 1 < Count && SampleCascade(Index + 1, Position, Normal, Slope, NextLit, NextEdge))
        {
            Lit = lerp(NextLit, Lit, Edge / CascadeBlend);
        }
        break;
    }
    const float Fade = saturate((Draw.Scene.ShadowDistance - Distance) / (ShadowFade * Draw.Scene.ShadowDistance));
    return lerp(1.0, Lit, Fade);
}

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input, uint Slot : SV_VulkanInstanceID)
{
    FVertexOutput Output;
    const uint Index = Draw.Visible[Slot];
    const FInstance Instance = Draw.Instances[Index];
    const float4 World = Transform(Instance.World, float4(Input.Position, 1.0));
    Output.Position = Transform(Draw.Scene.ViewProjection, World);
    Output.WorldPosition = World.xyz;

    // Normals ignore the location; uneven scale bends them slightly, which is fine for now
    Output.Normal = Transform(Instance.World, float4(Input.Normal, 0.0)).xyz;
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Instance = Index;
    return Output;
}

// What a pixel of a mesh's surface is, before light
struct FSurface
{
    // Linear base color, texture and tint together
    float3 BaseColor;

    float Metallic;
    float Roughness;

    // The normal on the side the eye sees
    float3 Normal;

    // Light it gives off itself, in nits
    float3 Emissive;
};

// The surface of Input's instance at Input's pixel
FSurface EvaluateSurface(FVertexOutput Input, bool bFrontFace)
{
    const FInstance Instance = Draw.Instances[Input.Instance];
    const float4 Sampled = WrappedTextures[NonUniformResourceIndex(Instance.Texture)].Sample(Input.TextureCoordinate);
    FSurface Surface;
    // Color images are sRGB textures, so the sample is already linear
    Surface.BaseColor = Sampled.rgb * Instance.BaseColor.rgb;
    Surface.Metallic = saturate(Instance.Metallic);
    Surface.Roughness = clamp(Instance.Roughness, 0.045, 1.0);

    // Both sides are drawn: on a back face the normal turns around
    const float3 Normal = normalize(Input.Normal);
    Surface.Normal = bFrontFace ? Normal : -Normal;
    Surface.Emissive = Instance.Emissive;
    return Surface;
}

// The luminance in nits that Surface at Position sends to the eye, lit by the sun and the sky
float3 ShadeLit(FSurface Surface, float3 Position)
{
    const float3 BaseColor = Surface.BaseColor;
    const float Metallic = Surface.Metallic;
    const float Alpha = Surface.Roughness * Surface.Roughness;
    const float Alpha2 = Alpha * Alpha;
    const float3 Normal = Surface.Normal;
    const float3 ToEye = normalize(Draw.Scene.Eye - Position);
    const float3 ToSun = -normalize(Draw.Scene.SunDirection);
    const float3 Half = normalize(ToEye + ToSun);
    const float NdotL = saturate(dot(Normal, ToSun));
    const float NdotV = max(dot(Normal, ToEye), 1e-4);
    const float NdotH = saturate(dot(Normal, Half));
    const float VdotH = saturate(dot(ToEye, Half));

    // Reflectance: dielectrics reflect 4% head on, metals their base color
    const float3 F0 = lerp(float3(0.04), BaseColor, Metallic);
    const float3 Fresnel = F0 + (1.0 - F0) * pow(1.0 - VdotH, 5.0);

    // GGX microfacets with height-correlated Smith visibility
    const float Denominator = NdotH * NdotH * (Alpha2 - 1.0) + 1.0;
    const float Distribution = Alpha2 / (Pi * Denominator * Denominator);
    const float Visibility = 0.5 / (NdotL * sqrt(NdotV * NdotV * (1.0 - Alpha2) + Alpha2) + NdotV * sqrt(NdotL * NdotL * (1.0 - Alpha2) + Alpha2) + 1e-5);
    const float3 Specular = Distribution * Visibility * Fresnel;
    const float3 Diffuse = (1.0 - Fresnel) * (1.0 - Metallic) * BaseColor / Pi;

    const float Shadow = NdotL > 0.0 ? SunShadow(Position, Normal, NdotL) : 0.0;
    float3 Luminance = (Diffuse + Specular) * Draw.Scene.SunLight * (NdotL * Shadow);
    Luminance += (BaseColor * (1.0 - Metallic) + F0) * Draw.Scene.AmbientLight;
    Luminance += Surface.Emissive;
    return Luminance;
}

// The lit scene
[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    const FSurface Surface = EvaluateSurface(Input, bFrontFace);
    return float4(ShadeLit(Surface, Input.WorldPosition) * Draw.Exposure.Exposure, 1.0);
}

// Where Position lies in the sun's shadow: the nearest cascade that holds it, or NoCascade, and
// whether its region of that cascade's map was drawn this frame
void FindCascade(float3 Position, out uint Cascade, out uint Region)
{
    const uint Count = Draw.Scene.CascadeCount;
    Cascade = NoCascade;
    Region = ShadowNone;
    const float Along = dot(Position, Draw.Scene.ViewForward);
    const float Distance = Draw.Scene.Orthographic != 0 ? abs(Along) * 2.0 : Along;
    if (Distance >= Draw.Scene.ShadowDistance)
    {
        return;
    }
    for (uint Index = 0; Index < Count; ++Index)
    {
        const FCascade Candidate = Draw.Scene.Cascades[Index];
        const float4 Clip = Transform(Candidate.ViewProjection, float4(Position, 1.0));
        const float2 Local = Clip.xy * 0.5 + 0.5;
        if (any(Local <= 0.0) || any(Local >= 1.0) || Clip.z <= 0.0)
        {
            continue;
        }
        Cascade = Index;
        if (Candidate.Kept == 0)
        {
            Region = ShadowEveryFrame;
            return;
        }
        const uint2 Cell = min(uint2(Local * 8.0), uint2(7));
        const uint Bit = Cell.y * 8 + Cell.x;
        const uint Word = Bit < 32 ? Candidate.RedrawnRegions.x : Candidate.RedrawnRegions.y;
        Region = ((Word >> (Bit % 32)) & 1) != 0 ? ShadowRedrawn : ShadowKept;
        return;
    }
}

// The view the scene's constants name, in place of the lit scene
[shader("fragment")]
float4 FragmentDebug(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    FSurface Surface = EvaluateSurface(Input, bFrontFace);
    const FInstance Instance = Draw.Instances[Input.Instance];

    // The mip level the sampler reads: how many texels one pixel steps over, in powers of two
    uint Width;
    uint Height;
    uint Levels;
    WrappedTextures[NonUniformResourceIndex(Instance.Texture)].GetDimensions(0, Width, Height, Levels);
    const float2 Texels = Input.TextureCoordinate * float2(Width, Height);
    const float Footprint = max(length(ddx(Texels)), length(ddy(Texels)));
    const float MipLevel = clamp(log2(max(Footprint, 1e-6)), 0.0, float(max(Levels, 1) - 1));

    if (Draw.Scene.ViewMode == DebugLighting)
    {
        // Every surface a rough middle gray that gives off nothing, so only the light differs
        Surface.BaseColor = float3(MiddleGray);
        Surface.Metallic = 0.0;
        Surface.Emissive = float3(0.0);
        return float4(ShadeLit(Surface, Input.WorldPosition) * Draw.Exposure.Exposure, 1.0);
    }
    FDebugPixel Pixel;
    Pixel.BaseColor = Surface.BaseColor;
    Pixel.Shade = 0.35 + 0.65 * saturate(dot(Surface.Normal, normalize(Draw.Scene.Eye - Input.WorldPosition)));
    Pixel.Draw = Instance.Batch;
    Pixel.Instance = Input.Instance;
    Pixel.MipLevel = Instance.Texture != 0 ? MipLevel : -1.0;
    FindCascade(Input.WorldPosition, Pixel.Cascade, Pixel.Region);
    Pixel.bMoved = (Instance.Flags & 2) != 0;
    return float4(DebugColor(Draw.Scene.ViewMode, Pixel, Draw.Scene.Ramp), 1.0);
}
