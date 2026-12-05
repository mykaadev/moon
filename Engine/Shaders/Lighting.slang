// Surfaces lit in physical units: the sun's light in lux, shadowed by cascaded shadow maps, and
// the sky's in nits. A surface is described by its base color, metalness, roughness, ambient
// occlusion and the light it gives off itself. The result is its luminance in nits
//
//     FSurface Surface;
//     Surface.Position = WorldPosition;
//     Surface.Normal = Normal;
//     ...
//     const float3 Luminance = ShadeSurface(Surface, Draw.Scene);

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
    float Unused;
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

    // The shadow map, how far shadows reach in centimeters, and the biases in texels
    uint ShadowTexture;
    float ShadowDistance;
    float DepthBias;
    float NormalBias;

    // One texel of the shared map, as a share of it; 1 for a view without perspective
    float2 ShadowTexel;
    uint Orthographic;
    uint Unused4;
};

// One point of a surface, as lighting sees it
struct FSurface
{
    // Where it is, in eye-relative world space
    float3 Position;

    // Its unit normal, on the side the eye sees
    float3 Normal;

    // Linear base color
    float3 BaseColor;

    // 0 for a dielectric, 1 for a metal
    float Metallic;

    // 0 for a mirror, 1 for fully rough
    float Roughness;

    // The share of the sky's light that reaches it, from 0 to 1
    float Occlusion;

    // Light it gives off itself, in nits
    float3 Emissive;
};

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

// Point moved by the matrix given by its columns
float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}

// How much of the sun reaches Position through cascade Index, filtered over about four texels;
// false when Position is outside the cascade. Edge is how far inside its tile it is. Slope is
// how steeply the surface leans away from the sun, as the tangent of the angle
bool SampleCascade(FSceneConstants* Scene, uint Index, float3 Position, float3 Normal, float Slope, out float Lit, out float Edge)
{
    const FCascade Cascade = Scene.Cascades[Index];
    Lit = 1.0;

    // Moved out along the normal by a few texels, so a surface does not shadow itself
    const float3 Moved = Position + Normal * (Scene.NormalBias * Cascade.TexelSize);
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
    const float Reference = Clip.z + Scene.DepthBias * (1.0 + Slope) * Cascade.TexelSize * Cascade.DepthPerCentimeter;
    const float2 Point = Cascade.Tile.xy + Local * Cascade.Tile.zw;
    float Sum = 0.0;
    for (int Y = -1; Y <= 1; ++Y)
    {
        for (int X = -1; X <= 1; ++X)
        {
            Sum += ShadowMaps[NonUniformResourceIndex(Scene.ShadowTexture)].SampleCmpLevelZero(Point + float2(X, Y) * Scene.ShadowTexel, Reference);
        }
    }
    Lit = Sum / 9.0;
    return true;
}

// How much of the sun reaches Position, whose normal is Normal and faces the sun by NdotL, from 0 in full shadow to 1
float SunShadow(FSceneConstants* Scene, float3 Position, float3 Normal, float NdotL)
{
    const uint Count = Scene.CascadeCount;
    if (Count == 0)
    {
        return 1.0;
    }

    // Without perspective, cascades lie around the eye, both ways along the view
    const float Along = dot(Position, Scene.ViewForward);
    const float Distance = Scene.Orthographic != 0 ? abs(Along) * 2.0 : Along;
    if (Distance >= Scene.ShadowDistance)
    {
        return 1.0;
    }
    const float Slope = min(sqrt(saturate(1.0 - NdotL * NdotL)) / max(NdotL, 0.05), MaxSlope);
    float Lit = 1.0;
    for (uint Index = 0; Index < Count; ++Index)
    {
        float Edge;
        if (!SampleCascade(Scene, Index, Position, Normal, Slope, Lit, Edge))
        {
            continue;
        }

        // Near the tile's edge it blends into the next cascade, so the change in sharpness has no seam
        float NextLit;
        float NextEdge;
        if (Edge < CascadeBlend && Index + 1 < Count && SampleCascade(Scene, Index + 1, Position, Normal, Slope, NextLit, NextEdge))
        {
            Lit = lerp(NextLit, Lit, Edge / CascadeBlend);
        }
        break;
    }
    const float Fade = saturate((Scene.ShadowDistance - Distance) / (ShadowFade * Scene.ShadowDistance));
    return lerp(1.0, Lit, Fade);
}

// The luminance Surface sends toward the eye, in nits, under the scene's lights
float3 ShadeSurface(FSurface Surface, FSceneConstants* Scene)
{
    const float Metallic = saturate(Surface.Metallic);
    const float Roughness = clamp(Surface.Roughness, 0.045, 1.0);
    const float Alpha = Roughness * Roughness;
    const float Alpha2 = Alpha * Alpha;

    const float3 Normal = Surface.Normal;
    const float3 ToEye = normalize(Scene.Eye - Surface.Position);
    const float3 ToSun = -normalize(Scene.SunDirection);
    const float3 Half = normalize(ToEye + ToSun);
    const float NdotL = saturate(dot(Normal, ToSun));
    const float NdotV = max(dot(Normal, ToEye), 1e-4);
    const float NdotH = saturate(dot(Normal, Half));
    const float VdotH = saturate(dot(ToEye, Half));

    // Reflectance: dielectrics reflect 4% head on, metals their base color
    const float3 F0 = lerp(float3(0.04), Surface.BaseColor, Metallic);
    const float3 Fresnel = F0 + (1.0 - F0) * pow(1.0 - VdotH, 5.0);

    // GGX microfacets with height-correlated Smith visibility
    const float Denominator = NdotH * NdotH * (Alpha2 - 1.0) + 1.0;
    const float Distribution = Alpha2 / (Pi * Denominator * Denominator);
    const float Visibility = 0.5 / (NdotL * sqrt(NdotV * NdotV * (1.0 - Alpha2) + Alpha2) + NdotV * sqrt(NdotL * NdotL * (1.0 - Alpha2) + Alpha2) + 1e-5);
    const float3 Specular = Distribution * Visibility * Fresnel;
    const float3 Diffuse = (1.0 - Fresnel) * (1.0 - Metallic) * Surface.BaseColor / Pi;

    const float Shadow = NdotL > 0.0 ? SunShadow(Scene, Surface.Position, Normal, NdotL) : 0.0;
    float3 Luminance = (Diffuse + Specular) * Scene.SunLight * (NdotL * Shadow);
    Luminance += (Surface.BaseColor * (1.0 - Metallic) + F0) * Scene.AmbientLight * Surface.Occlusion;
    Luminance += Surface.Emissive;
    return Luminance;
}
