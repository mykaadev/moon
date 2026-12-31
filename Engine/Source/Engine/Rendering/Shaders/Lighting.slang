// Surfaces lit in physical units, from sun, local lights and all-around light, in nits

import Clouds;
import Common;
import Instance;
import LightGrid;
import ShadowPages;
import Wind;

// The velocity of a pixel whose mesh stood still, so only the view may have moved it
static const float OnlyViewMoved = 60000.0;

// What every pass of one view reads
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

    // The light from all around, in nits: sky above the horizon, ground below
    float3 AmbientSky;
    float Unused3;
    float3 AmbientGround;
    float Unused4;

    // Which way the eye looks
    float3 ViewForward;
    uint Unused5;

    // How far shadows reach in centimeters, and the biases in texels
    float ShadowDistance;
    float DepthBias;
    float NormalBias;

    // 1 for a view without perspective
    uint Orthographic;

    // What the debug entry point shows
    uint ViewColor;
    uint Unused6;

    // The pages of the sun's shadow map; null for no shadows
    FShadowPages* Shadows;

    // The colors the debug entry point draws with, in display space
    float4 Ramp[8];

    // The point and spot lights, and which of them reach each part of the view
    FLightGrid LightGrid;

    // Toward the sky's sun, its noon ground light in lux, and the star brightness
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

    // The moon's right side and its north, as the eye sees them
    float3 MoonRight;
    uint Unused9;
    float3 MoonUp;
    uint Unused10;
    float3 MoonLight;
    uint Unused11;

    // The glow of the air by the moon and stars where nothing shows through, in nits
    float3 NightAir;
    uint Unused12;

    // The clouds
    FClouds Clouds;

    // World to clip space last frame, by column, seen from last frame's eye, and how far the eye moved since
    float4 LastViewProjection[4];
    float3 EyeMoved;
    uint Unused13;

    // The picture's size, and how far this frame draws the scene to the right and down, in pixels
    float2 PictureSize;
    float2 Shift;

    // The images of the light and the depth behind see-through surfaces; 0 when the view has no water
    uint BehindLight;
    uint BehindDepth;

    // The nearest distance seen, in centimeters, and the time in seconds that waves go by
    float NearClip;
    float Time;

    // The view of the sky, 0 without a sky, and where the eye is over the planet, in kilometers
    uint SkyView;
    float SkyHeight;
    float SkyRadius;

    // How high the eye is above the thickest fog, in centimeters
    float FogAbove;

    // The share of light that fog sends on per color, and its loss per centimeter at its thickest; 0 for no fog
    float3 FogColor;
    float FogLoss;

    // The height that fog thins over, in centimeters
    float FogHeight;

    // The image of the depth of the water alone; 0 when the view does not have both water and glass
    uint WaterDepth;

    // The wind; null when nothing sways
    FWind* Wind;

    // The scene values that materials read, by their places
    FSceneValue* Values;

    // The group of each section; null but in the view of the scene's groups
    uint* SectionGroups;
};

// One point of a surface, as lighting sees it
struct FSurface
{
    // Where it is, in eye-relative world space
    float3 Position;

    // Its unit normal, on the side the eye sees
    float3 Normal;

    // The unit normal smoothed between vertices, used to look up shadows
    float3 VertexNormal;

    // How far it may lie from the full mesh, in centimeters: simpler triangles would else lie in the shadow of finer ones
    float Stray;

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

// The share of the shadow distance over which shadows fade out
static const float ShadowFade = 0.1;

// The most the depth bias grows on a surface leaning away from the sun, in times the bias
static const float MaxSlope = 4.0;

// The least a surface faces the sun, from 0 to 1, when its slope is worked out
static const float LeastFacing = 0.05;

// How far Position lies along the view for the shadows
float GetShadowDistance(FSceneConstants* Scene, float3 Position)
{
    const float Along = dot(Position, Scene.ViewForward);
    return Scene.Orthographic != 0 ? abs(Along) * 2.0 : Along;
}

// How much of the sun reaches Position, from the sharpest page at level Level or above, filtered over about four
// texels. The surface there may lie Stray centimeters behind the one that casts the shadow
float SampleShadow(FSceneConstants* Scene, uint Level, float3 Position, float3 Normal, float Slope, float Stray)
{
    FShadowPages* Pages = Scene.Shadows;
    const FShadowPlace Place = FindShadowPage(Pages, Level, Position);
    if (Place.Entry == 0)
    {
        return 1.0;
    }

    // Moved out along the normal, by less than the page's border, so it stays on the page
    const float TexelSize = Pages.Levels[Place.Level].TexelSize;
    const float3 Out = Normal * Scene.NormalBias;
    const float2 Texel = GetPageCorner(Place.Entry & 0xFFFu) + ShadowPageBorder + Place.Inside * ShadowPageInside
                         + float2(dot(Pages.Right, Out), dot(Pages.Down, Out));

    // Reversed depth: lit where its depth is at least the map's, biased by the slope and by how far the surface strays
    const float DepthPerTexel = TexelSize * Pages.DepthPerCentimeter;
    const float Along = dot(Pages.Along, Position + Out * TexelSize);
    const float Reference = GetShadowDepth(Pages, Along, GetCellsAway(Pages, Place.Entry))
                            + Scene.DepthBias * DepthPerTexel * (1.0 + Slope)
                            + Stray * Pages.DepthPerCentimeter * length(float2(1.0, Slope));

    // How much deeper the surface itself lies for each texel aside. A leaning wall is then compared with its own depth
    // at every texel, and needs no large bias, which would shorten the shadows on it
    const float2 Lean = float2(dot(Pages.Right, Normal), dot(Pages.Down, Normal))
                        / max(-dot(Pages.Along, Normal), LeastFacing) * DepthPerTexel;

    // The mean of three by three blended samples: four by four texels, of which the outer ones count in part
    const float2 Share = frac(Texel - 0.5);
    const int2 First = int2(floor(Texel - 0.5)) - 1;
    const float4 Columns = float4(1.0 - Share.x, 1.0, 1.0, Share.x);
    const float4 Rows = float4(1.0 - Share.y, 1.0, 1.0, Share.y);
    float Sum = 0.0;
    for (int Y = 0; Y < 4; ++Y)
    {
        for (int X = 0; X < 4; ++X)
        {
            const int2 Read = First + int2(X, Y);
            const float Depth = DepthMaps[NonUniformResourceIndex(Pages.Map)].Load(int3(Read, 0));
            const float Own = Reference - dot(Lean, float2(Read) + 0.5 - Texel);
            Sum += Own >= Depth ? Columns[X] * Rows[Y] : 0.0;
        }
    }
    return Sum / 9.0;
}

// How much of the sun reaches Position, from 0 in full shadow to 1
float SunShadow(FSceneConstants* Scene, float3 Position, float3 Normal, float NdotL, float Stray)
{
    const float Left = Scene.ShadowDistance - GetShadowDistance(Scene, Position);
    if (Scene.Shadows == nullptr || Left <= 0.0)
    {
        return 1.0;
    }
    const float Slope = min(sqrt(saturate(1.0 - NdotL * NdotL)) / max(NdotL, LeastFacing), MaxSlope);
    const float Level = GetShadowLevel(Scene.Shadows, Position, Scene.Shadows.State->Bias);
    const uint Sharp = uint(Level);
    float Lit = SampleShadow(Scene, Sharp, Position, Normal, Slope, Stray);

    // Before a level ends it blends into the next one, so the change in sharpness has no seam
    const float Blend = (Level - float(Sharp) - 1.0 + ShadowLevelBlend) / ShadowLevelBlend;
    if (Blend > 0.0 && Sharp + 1 < Scene.Shadows.LevelCount)
    {
        Lit = lerp(Lit, SampleShadow(Scene, Sharp + 1, Position, Normal, Slope, Stray), Blend);
    }
    return lerp(1.0, Lit, saturate(Left / (ShadowFade * Scene.ShadowDistance)));
}

// How much of the sun a shadow takes from the air at Position, 0 for lit to 1 for full shadow
float GetAirShade(FSceneConstants* Scene, float3 Position)
{
    const float Left = Scene.ShadowDistance - GetShadowDistance(Scene, Position);
    if (Scene.Shadows == nullptr || Left <= 0.0)
    {
        return 0.0;
    }
    FShadowPages* Pages = Scene.Shadows;
    const FShadowPlace Place =
        FindShadowPage(Pages, uint(GetShadowLevel(Pages, Position, Pages.State->Bias)), Position);
    if (Place.Entry == 0)
    {
        return 0.0;
    }
    const float2 Texel = GetPageCorner(Place.Entry & 0xFFFu) + ShadowPageBorder + Place.Inside * ShadowPageInside;
    const float Depth = GetShadowDepth(Pages, dot(Pages.Along, Position), GetCellsAway(Pages, Place.Entry));
    const float Lit =
        DepthMaps[NonUniformResourceIndex(Pages.Map)].SampleCmpLevelZero(Texel * Pages.PoolTexel, Depth);
    return (1.0 - Lit) * saturate(Left / (ShadowFade * Scene.ShadowDistance));
}

// The all-around light arriving from Direction in nits
float3 AmbientFrom(FSceneConstants* Scene, float3 Direction, float Sharpness)
{
    return lerp(Scene.AmbientGround, Scene.AmbientSky, saturate(0.5 + 0.5 * Direction.z * Sharpness));
}

// The share of all-around light a surface reflects as specular, an analytic GGX fit
float3 AmbientReflectance(float3 F0, float Roughness, float NdotV)
{
    const float4 Smooth = float4(-1.0, -0.0275, -0.572, 0.022);
    const float4 Rough = float4(1.0, 0.0425, 1.04, -0.04);
    const float4 Fit = Roughness * Smooth + Rough;
    const float Scale = min(Fit.x * Fit.x, exp2(-9.28 * NdotV)) * Fit.x + Fit.y;
    const float2 Terms = float2(-1.04, 1.04) * Scale + Fit.zw;
    return F0 * Terms.x + Terms.y;
}

// The share of light from ToLight sent toward ToEye: GGX specular plus diffuse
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

// The illuminance in lux that Light gives a point Offset away, in centimeters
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
                             ? SunShadow(Scene, Surface.Position, Surface.VertexNormal, VertexNdotL, Surface.Stray)
                             : 0.0;
    float3 Outgoing = float3(0.0);
    if (Shadow > 0.0)
    {
        const float3 Reflected = Response(Normal, Surface.BaseColor, Metallic, Alpha2, F0, ToEye, NdotV, ToSun);
        Outgoing = Reflected * Scene.SunLight * (NdotL * Shadow * GetCloudShadow(Scene.Clouds, Surface.Position - Scene.Eye));
    }

    // The point and spot lights that reach the surface's cell, unshadowed; one behind the triangle gives nothing
    const FLightGrid LightGrid = Scene.LightGrid;
    const uint2 Found = FindLights(LightGrid, Surface.Position);
    for (uint Index = 0; Index < Found.y; ++Index)
    {
        const FLight Light = GetLight(LightGrid, Found, Index);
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

    // The all-around light: diffuse reads along the normal, specular along the mirror direction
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
