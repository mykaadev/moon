// Meshes lit in physical units: the sun's light in lux, the sky's in nits, surfaces described
// by their base color, metalness and roughness. The sun's light is shadowed by cascaded shadow
// maps. The result is scene luminance in nits, scaled by the exposure the last frame measured
// so that it fits in half floats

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
    float4 Emissive;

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

// An sRGB-encoded color in linear light
float3 ToLinear(float3 Color)
{
    return lerp(pow((Color + 0.055) / 1.055, 2.4), Color / 12.92, step(Color, 0.04045));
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
    float Sum = 0.0;
    for (int Y = -1; Y <= 1; ++Y)
    {
        for (int X = -1; X <= 1; ++X)
        {
            Sum += ShadowMaps[NonUniformResourceIndex(Draw.Scene.ShadowTexture)].SampleCmpLevelZero(Point + float2(X, Y) * Draw.Scene.ShadowTexel, Reference);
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

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace) : SV_Target
{
    const FInstance Instance = Draw.Instances[Input.Instance];
    const float4 Sampled = WrappedTextures[NonUniformResourceIndex(Instance.Texture)].Sample(Input.TextureCoordinate);
    const float3 BaseColor = ToLinear(Sampled.rgb) * Instance.BaseColor.rgb;
    const float Metallic = saturate(Instance.Metallic);
    const float Roughness = clamp(Instance.Roughness, 0.045, 1.0);
    const float Alpha = Roughness * Roughness;
    const float Alpha2 = Alpha * Alpha;

    // Both sides are drawn: on a back face the normal turns around
    float3 Normal = normalize(Input.Normal);
    Normal = bFrontFace ? Normal : -Normal;
    const float3 ToEye = normalize(Draw.Scene.Eye - Input.WorldPosition);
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

    const float Shadow = NdotL > 0.0 ? SunShadow(Input.WorldPosition, Normal, NdotL) : 0.0;
    float3 Luminance = (Diffuse + Specular) * Draw.Scene.SunLight * (NdotL * Shadow);
    Luminance += (BaseColor * (1.0 - Metallic) + F0) * Draw.Scene.AmbientLight;
    Luminance += Instance.Emissive.rgb;
    return float4(Luminance * Draw.Exposure.Exposure, 1.0);
}
