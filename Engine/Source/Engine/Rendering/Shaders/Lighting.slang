// Surfaces lit in physical units: the sun's light in lux, shadowed by cascaded shadow maps; point
// and spot lights in candela, unshadowed, each ending at its range; and the light from all around
// in nits: the sky above and the lit ground below. A surface is
// described by its base color, metalness, roughness, ambient occlusion and the light it gives
// off itself. The result is its luminance in nits
//
//     FSurface Surface;
//     Surface.Position = WorldPosition;
//     Surface.Normal = Normal;
//     ...
//     const float3 Luminance = ShadeSurface(Surface, Draw.Scene);

import Clouds;
import Common;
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

    // 1 for the kept cascade, whose still casters are drawn only where they changed
    uint Kept;

    // How far along the view it reaches, in centimeters; with perspective, a point past it takes a later cascade
    float SplitDistance;
};

// A point or spot light, placed relative to the eye
struct FLight
{
    // Where it is, and how far it reaches in centimeters
    float3 Position;
    float Range;

    // The direction it shines along, and the cosine of the angle from it where its light ends
    float3 Direction;
    float CosOuter;

    // Its brightness along its axis in candela, times its color, and the cosine of the angle
    // inside which it shines fully
    float3 Intensity;
    float CosInner;
};

// The most point and spot lights one view draws
static const uint MaxLights = 32;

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

    // The light from all around, in nits: the sky's above the horizon and the ground's below.
    // Each is the light a diffuse surface facing straight up (or down) receives, divided by pi,
    // so a blend between them by the normal's height is exact for two even halves
    float3 AmbientSky;
    float Unused3;
    float3 AmbientGround;
    float Unused4;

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

    // How many point and spot lights the view draws, and what the debug entry point shows
    uint LightCount;
    uint ViewMode;
    uint Unused5;
    uint Unused6;

    // The colors the debug entry point draws with, in display space
    float4 Ramp[8];

    // Those lights, nearest the eye first
    FLight Lights[MaxLights];

    // Toward the sun of the sky, which at night is not the light above, and its light on the ground at noon, in lux. How
    // bright the stars and the Milky Way are
    float3 SkySunDirection;
    float StarBrightness;
    float3 SkySunLight;
    float MilkyWayBrightness;

    // The axes of the galaxy in the world, and the picture of the Milky Way; 0 for none
    float3 GalaxyX;
    uint MilkyWay;
    float3 GalaxyY;
    uint Unused7;
    float3 GalaxyZ;
    uint Unused8;

    // Toward the moon, and half its width in radians; 0 for no moon
    float3 MoonDirection;
    float MoonRadius;

    // The moon's right side and its north, as the eye sees them, and how bright its ground is in full sun, in nits
    float3 MoonRight;
    uint Unused9;
    float3 MoonUp;
    uint Unused10;
    float3 MoonLight;
    uint Unused11;

    // The glow of the air by the moon and the stars where it is so deep that nothing shows through, in nits. The sky light's
    // shader writes it
    float3 NightAir;
    uint Unused12;

    // The clouds
    FClouds Clouds;
};

// One point of a surface, as lighting sees it
struct FSurface
{
    // Where it is, in eye-relative world space
    float3 Position;

    // Its unit normal, on the side the eye sees
    float3 Normal;

    // The unit normal smoothed between the vertices, on the side the eye sees, before the normal
    // image tilts it: shadows are looked up along it, since the shadow map holds the triangles
    // as they are
    float3 VertexNormal;

    // Linear base color
    float3 BaseColor;

    // 0 for a dielectric, 1 for a metal
    float Metallic;

    // 0 for a mirror, 1 for fully rough
    float Roughness;

    // The share of the light from all around that reaches it, from 0 to 1
    float Occlusion;

    // Light it gives off itself, in nits
    float3 Emissive;
};

// The share of a cascade's tile, at its edges, over which it blends into the next cascade
static const float CascadeBlend = 0.08;

// The share of the shadow distance over which shadows fade out
static const float ShadowFade = 0.1;

// The most the depth bias grows on a surface leaning away from the sun, in times the bias
static const float MaxSlope = 4.0;

// How far Position lies along the view for the shadows: without perspective, cascades lie
// around the eye, both ways along the view
float GetShadowDistance(FSceneConstants* Scene, float3 Position)
{
    const float Along = dot(Position, Scene.ViewForward);
    return Scene.Orthographic != 0 ? abs(Along) * 2.0 : Along;
}

// Where Position, moved out along Normal by a few texels so a surface does not shadow itself,
// lands in cascade Index: Clip in its clip space, Local in its tile from 0 to 1, Edge how far
// inside the tile, less the texels at its edges left for the filter. False outside the tile
bool PlaceInCascade(FSceneConstants* Scene, uint Index, float3 Position, float3 Normal,
                    out float4 Clip, out float2 Local, out float Edge)
{
    const FCascade Cascade = Scene.Cascades[Index];
    const float3 Moved = Position + Normal * (Scene.NormalBias * Cascade.TexelSize);
    Clip = Transform(Cascade.ViewProjection, float4(Moved, 1.0));
    Local = Clip.xy * 0.5 + 0.5;
    Edge = min(min(Local.x, 1.0 - Local.x), min(Local.y, 1.0 - Local.y)) - 3.0 * Cascade.TileTexel;
    return Edge > 0.0 && Clip.z > 0.0;
}

// The nearest cascade Index that holds Position, whose normal is Normal, with where Position
// lands in it; false past the shadows or outside every cascade. With perspective, a cascade
// serves only up to its split distance, so its casters can be culled to its part of the view
bool SelectCascade(FSceneConstants* Scene, float3 Position, float3 Normal,
                   out uint Index, out float4 Clip, out float2 Local, out float Edge)
{
    Clip = float4(0.0);
    Local = float2(0.0);
    Edge = 0.0;
    Index = 0;
    const float Distance = GetShadowDistance(Scene, Position);
    if (Distance >= Scene.ShadowDistance)
    {
        return false;
    }
    for (; Index < Scene.CascadeCount; ++Index)
    {
        if (Scene.Orthographic == 0 && Distance > Scene.Cascades[Index].SplitDistance)
        {
            continue;
        }
        if (PlaceInCascade(Scene, Index, Position, Normal, Clip, Local, Edge))
        {
            return true;
        }
    }
    return false;
}

// How much of the sun reaches a point at Clip and Local in cascade Index, filtered over about
// four texels. Slope is how steeply the surface leans away from the sun, as the tangent of the angle
float SampleCascade(FSceneConstants* Scene, uint Index, float4 Clip, float2 Local, float Slope)
{
    const FCascade Cascade = Scene.Cascades[Index];

    // Reversed depth: the surface is lit where its depth, moved toward the sun, is at least the
    // map's. The filter reads texels a texel away, which a leaning surface passes nearer the sun,
    // so the bias grows with the slope
    const float Reference = Clip.z + Scene.DepthBias * (1.0 + Slope) * Cascade.TexelSize * Cascade.DepthPerCentimeter;
    const float2 Point = Cascade.Tile.xy + Local * Cascade.Tile.zw;
    const float2 MapTexel = Cascade.TileTexel * Cascade.Tile.zw;
    float Sum = 0.0;
    for (int Y = -1; Y <= 1; ++Y)
    {
        for (int X = -1; X <= 1; ++X)
        {
            const float2 Place = Point + float2(X, Y) * MapTexel;
            Sum += DepthMaps[NonUniformResourceIndex(Cascade.TextureIndex)].SampleCmpLevelZero(Place, Reference);
        }
    }
    return Sum / 9.0;
}

// How much of the sun reaches Position, whose normal is Normal and faces the sun by NdotL, from 0 in full shadow to 1
float SunShadow(FSceneConstants* Scene, float3 Position, float3 Normal, float NdotL)
{
    uint Index;
    float4 Clip;
    float2 Local;
    float Edge;
    if (!SelectCascade(Scene, Position, Normal, Index, Clip, Local, Edge))
    {
        return 1.0;
    }
    const float Slope = min(sqrt(saturate(1.0 - NdotL * NdotL)) / max(NdotL, 0.05), MaxSlope);
    float Lit = SampleCascade(Scene, Index, Clip, Local, Slope);

    // Near the tile's edge it blends into the next cascade, so the change in sharpness has no seam
    float4 NextClip;
    float2 NextLocal;
    float NextEdge;
    if (Edge < CascadeBlend && Index + 1 < Scene.CascadeCount
        && PlaceInCascade(Scene, Index + 1, Position, Normal, NextClip, NextLocal, NextEdge))
    {
        Lit = lerp(SampleCascade(Scene, Index + 1, NextClip, NextLocal, Slope), Lit, Edge / CascadeBlend);
    }
    const float Left = Scene.ShadowDistance - GetShadowDistance(Scene, Position);
    const float Fade = saturate(Left / (ShadowFade * Scene.ShadowDistance));
    return lerp(1.0, Lit, Fade);
}

// The light from all around arriving from Direction, a unit vector, in nits. Sharpness above 1
// moves the change between the sky and the ground closer to the horizon, as a mirror sees it
float3 AmbientFrom(FSceneConstants* Scene, float3 Direction, float Sharpness)
{
    return lerp(Scene.AmbientGround, Scene.AmbientSky, saturate(0.5 + 0.5 * Direction.z * Sharpness));
}

// The share of the light from all around that a surface reflects as specular light, with
// reflectance F0 head on, by roughness and the angle to the eye: an analytic fit of GGX
// reflectance integrated over the hemisphere
float3 AmbientReflectance(float3 F0, float Roughness, float NdotV)
{
    const float4 Smooth = float4(-1.0, -0.0275, -0.572, 0.022);
    const float4 Rough = float4(1.0, 0.0425, 1.04, -0.04);
    const float4 Fit = Roughness * Smooth + Rough;
    const float Scale = min(Fit.x * Fit.x, exp2(-9.28 * NdotV)) * Fit.x + Fit.y;
    const float2 Terms = float2(-1.04, 1.04) * Scale + Fit.zw;
    return F0 * Terms.x + Terms.y;
}

// The share of the light arriving from ToLight that a surface sends toward ToEye, per steradian:
// GGX microfacets with height-correlated Smith visibility, and diffuse light for what the
// surface does not reflect. Every direction is a unit vector
float3 Response(float3 Normal, float3 BaseColor, float Metallic, float Alpha2, float3 F0,
                float3 ToEye, float NdotV, float3 ToLight)
{
    const float3 Half = normalize(ToEye + ToLight);
    const float NdotL = saturate(dot(Normal, ToLight));
    const float NdotH = saturate(dot(Normal, Half));
    const float VdotH = saturate(dot(ToEye, Half));
    const float3 Fresnel = F0 + (1.0 - F0) * pow(1.0 - VdotH, 5.0);
    const float Denominator = NdotH * NdotH * (Alpha2 - 1.0) + 1.0;
    const float Distribution = Alpha2 / (Pi * Denominator * Denominator);
    const float ViewTerm = NdotL * sqrt(NdotV * NdotV * (1.0 - Alpha2) + Alpha2);
    const float LightTerm = NdotV * sqrt(NdotL * NdotL * (1.0 - Alpha2) + Alpha2);
    const float Visibility = 0.5 / (ViewTerm + LightTerm + 1e-5);
    const float3 Specular = Distribution * Visibility * Fresnel;
    const float3 Diffuse = (1.0 - Fresnel) * (1.0 - Metallic) * BaseColor / Pi;
    return Diffuse + Specular;
}

// The illuminance in lux that Light gives a point Offset away from it, in centimeters, before
// the angle of the surface: its candela over the squared distance in meters, faded to nothing at
// its range and outside its cone
float3 LightIlluminance(FLight Light, float3 Offset)
{
    const float Distance2 = max(dot(Offset, Offset), 1.0);
    const float Ratio2 = Distance2 / (Light.Range * Light.Range);
    const float Window = saturate(1.0 - Ratio2 * Ratio2);
    const float Cosine = dot(Offset, Light.Direction) * rsqrt(Distance2);
    const float Cone = saturate((Cosine - Light.CosOuter) / (Light.CosInner - Light.CosOuter));
    return Light.Intensity * (10000.0 / Distance2) * (Window * Window) * (Cone * Cone);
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
    const float NdotV = max(dot(Normal, ToEye), 1e-4);

    // Reflectance: dielectrics reflect 4% head on, metals their base color
    const float3 F0 = lerp(float3(0.04), Surface.BaseColor, Metallic);

    // The sun, shadowed along the triangle's own normal
    const float3 ToSun = -normalize(Scene.SunDirection);
    const float NdotL = saturate(dot(Normal, ToSun));
    const float VertexNdotL = dot(Surface.VertexNormal, ToSun);
    const float Shadow = NdotL > 0.0 && VertexNdotL > 0.0
                             ? SunShadow(Scene, Surface.Position, Surface.VertexNormal, VertexNdotL)
                             : 0.0;
    float3 Outgoing = float3(0.0);
    if (Shadow > 0.0)
    {
        const float3 Reflected = Response(Normal, Surface.BaseColor, Metallic, Alpha2, F0, ToEye, NdotV, ToSun);
        Outgoing = Reflected * Scene.SunLight * (NdotL * Shadow * GetCloudShadow(Scene.Clouds, Surface.Position - Scene.Eye));
    }

    // The point and spot lights, unshadowed; a light behind the triangle gives nothing
    for (uint Index = 0; Index < Scene.LightCount; ++Index)
    {
        const FLight Light = Scene.Lights[Index];
        const float3 Offset = Surface.Position - Light.Position;
        if (dot(Offset, Offset) >= Light.Range * Light.Range)
        {
            continue;
        }
        const float3 ToLight = -normalize(Offset);
        const float LightNdotL = saturate(dot(Normal, ToLight));
        if (LightNdotL <= 0.0 || dot(Surface.VertexNormal, ToLight) <= 0.0)
        {
            continue;
        }
        const float3 Reflected = Response(Normal, Surface.BaseColor, Metallic, Alpha2, F0, ToEye, NdotV, ToLight);
        Outgoing += Reflected * LightIlluminance(Light, Offset) * LightNdotL;
    }

    // The light from all around: diffuse light gathers it along the normal; specular light reads it
    // along the mirror direction, bent toward the normal on rough surfaces, where the lobe is wide
    const float3 Mirror = reflect(-ToEye, Normal);
    const float Glossy = (1.0 - Alpha) * (sqrt(1.0 - Alpha) + Alpha);
    const float3 Lobe = normalize(lerp(Normal, Mirror, Glossy));
    const float3 AmbientDiffuse = Surface.BaseColor * (1.0 - Metallic) * AmbientFrom(Scene, Normal, 1.0);
    const float3 AmbientSpecular = AmbientReflectance(F0, Roughness, NdotV)
                                   * AmbientFrom(Scene, Lobe, 1.0 / max(Alpha, 0.01));
    Outgoing += (AmbientDiffuse + AmbientSpecular) * Surface.Occlusion;
    Outgoing += Surface.Emissive;
    return Outgoing;
}
