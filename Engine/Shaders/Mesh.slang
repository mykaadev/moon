// Meshes lit in physical units: the sun's light in lux, the sky's in nits, surfaces described
// by their base color, metalness and roughness. The sun's light is shadowed by cascaded shadow
// maps. The result is scene luminance in nits, scaled by the exposure the last frame measured
// so that it fits in half floats. A second fragment entry draws the debug views instead

import DebugViews;
import Instance;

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

// How far Position lies along the view for the shadows: without perspective, cascades lie
// around the eye, both ways along the view
float GetShadowDistance(float3 Position)
{
    const float Along = dot(Position, Draw.Scene.ViewForward);
    return Draw.Scene.Orthographic != 0 ? abs(Along) * 2.0 : Along;
}

// Where Position, moved out along Normal by a few texels so a surface does not shadow itself,
// lands in cascade Index: Clip in its clip space, Local in its tile from 0 to 1, Edge how far
// inside the tile, less the texels at its edges left for the filter. False outside the tile
bool PlaceInCascade(uint Index, float3 Position, float3 Normal, out float4 Clip, out float2 Local, out float Edge)
{
    const FCascade Cascade = Draw.Scene.Cascades[Index];
    const float3 Moved = Position + Normal * (Draw.Scene.NormalBias * Cascade.TexelSize);
    Clip = Transform(Cascade.ViewProjection, float4(Moved, 1.0));
    Local = Clip.xy * 0.5 + 0.5;
    Edge = min(min(Local.x, 1.0 - Local.x), min(Local.y, 1.0 - Local.y)) - 3.0 * Cascade.TileTexel;
    return Edge > 0.0 && Clip.z > 0.0;
}

// The cascade that shades Position, whose normal is Normal: the nearest that holds it, or
// NoCascade past the shadows or outside them all, with where Position lands in it
uint SelectCascade(float3 Position, float3 Normal, out float4 Clip, out float2 Local, out float Edge)
{
    Clip = float4(0.0);
    Local = float2(0.0);
    Edge = 0.0;
    if (GetShadowDistance(Position) >= Draw.Scene.ShadowDistance)
    {
        return NoCascade;
    }
    for (uint Index = 0; Index < Draw.Scene.CascadeCount; ++Index)
    {
        if (PlaceInCascade(Index, Position, Normal, Clip, Local, Edge))
        {
            return Index;
        }
    }
    return NoCascade;
}

// How much of the sun reaches a point at Clip and Local in cascade Index, filtered over about
// four texels. Slope is how steeply the surface leans away from the sun, as the tangent of the angle
float SampleCascade(uint Index, float4 Clip, float2 Local, float Slope)
{
    const FCascade Cascade = Draw.Scene.Cascades[Index];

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
    return Sum / 9.0;
}

// How much of the sun reaches Position, whose normal is Normal and faces the sun by NdotL, from 0 in full shadow to 1
float SunShadow(float3 Position, float3 Normal, float NdotL)
{
    float4 Clip;
    float2 Local;
    float Edge;
    const uint Index = SelectCascade(Position, Normal, Clip, Local, Edge);
    if (Index == NoCascade)
    {
        return 1.0;
    }
    const float Slope = min(sqrt(saturate(1.0 - NdotL * NdotL)) / max(NdotL, 0.05), MaxSlope);
    float Lit = SampleCascade(Index, Clip, Local, Slope);

    // Near the tile's edge it blends into the next cascade, so the change in sharpness has no seam
    float4 NextClip;
    float2 NextLocal;
    float NextEdge;
    if (Edge < CascadeBlend && Index + 1 < Draw.Scene.CascadeCount && PlaceInCascade(Index + 1, Position, Normal, NextClip, NextLocal, NextEdge))
    {
        Lit = lerp(SampleCascade(Index + 1, NextClip, NextLocal, Slope), Lit, Edge / CascadeBlend);
    }
    const float Fade = saturate((Draw.Scene.ShadowDistance - GetShadowDistance(Position)) / (ShadowFade * Draw.Scene.ShadowDistance));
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
    Surface.Metallic = Instance.GetMetallic();
    Surface.Roughness = max(Instance.GetRoughness(), 0.045);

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

// Where Position, whose normal is Normal, lies in the sun's shadow: the cascade that shades it,
// or NoCascade, and whether its region of that cascade's map was drawn this frame
void FindCascade(float3 Position, float3 Normal, out uint Cascade, out uint Region)
{
    float4 Clip;
    float2 Local;
    float Edge;
    Cascade = SelectCascade(Position, Normal, Clip, Local, Edge);
    if (Cascade == NoCascade)
    {
        Region = ShadowNone;
        return;
    }
    const FCascade Candidate = Draw.Scene.Cascades[Cascade];
    if (Candidate.Kept == 0)
    {
        Region = ShadowEveryFrame;
        return;
    }
    const uint2 Cell = min(uint2(Local * 8.0), uint2(7));
    const uint Bit = Cell.y * 8 + Cell.x;
    const uint Word = Bit < 32 ? Candidate.RedrawnRegions.x : Candidate.RedrawnRegions.y;
    Region = ((Word >> (Bit % 32)) & 1) != 0 ? ShadowRedrawn : ShadowKept;
}

// The view the scene's constants name, in place of the lit scene
[shader("fragment")]
float4 FragmentDebug(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    FSurface Surface = EvaluateSurface(Input, bFrontFace);
    const uint Mode = Draw.Scene.ViewMode;
    if (Mode == DebugLighting)
    {
        // Every surface a fully rough middle gray that gives off nothing, so only the light differs
        Surface.BaseColor = float3(MiddleGray);
        Surface.Metallic = 0.0;
        Surface.Roughness = 1.0;
        Surface.Emissive = float3(0.0);
        return float4(ShadeLit(Surface, Input.WorldPosition) * Draw.Exposure.Exposure, 1.0);
    }
    const FInstance Instance = Draw.Instances[Input.Instance];
    FDebugPixel Pixel;
    Pixel.BaseColor = Surface.BaseColor;
    Pixel.Shade = 0.35 + 0.65 * saturate(dot(Surface.Normal, normalize(Draw.Scene.Eye - Input.WorldPosition)));
    Pixel.Draw = Instance.Batch;
    Pixel.Instance = Instance.Id;
    Pixel.bMoved = (Instance.Flags & InstanceMoved) != 0;

    // The mip level the sampler reads, anisotropic filtering included
    Pixel.MipLevel = -1.0;
    if (Mode == DebugMipLevels && Instance.Texture != 0)
    {
        Pixel.MipLevel = WrappedTextures[NonUniformResourceIndex(Instance.Texture)].CalculateLevelOfDetail(Input.TextureCoordinate);
    }
    Pixel.Cascade = NoCascade;
    Pixel.Region = ShadowNone;
    if (Mode == DebugShadowCascades || Mode == DebugShadowRegions)
    {
        FindCascade(Input.WorldPosition, Surface.Normal, Pixel.Cascade, Pixel.Region);
    }
    return float4(DebugColor(Mode, Pixel, Draw.Scene.Ramp), 1.0);
}
